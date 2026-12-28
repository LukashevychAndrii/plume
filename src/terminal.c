#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "error.h"
#include "memory.h"
#include "terminal.h"

#define VT_ESC              "\x1b"
#define VT_CLEAR_SCREEN     "\x1b[2J"
#define VT_CURSOR_HOME      "\x1b[H"
#define VT_ENTER_ALT_SCREEN "\x1b[?1049h"
#define VT_LEAVE_ALT_SCREEN "\x1b[?1049l"
#define VT_HIDE_CURSOR      "\x1b[?25l"
#define VT_SHOW_CURSOR      "\x1b[?25h"
#define VT_ERASE_LINE_RIGHT "\x1b[0K"

typedef struct
{
    HANDLE input;
    HANDLE output;
    DWORD original_input_mode;
    DWORD original_output_mode;
} Console;

typedef struct
{
    HANDLE buffer;
    SHORT rows;
    SHORT cols;
} Screen;

static Console console = {0};
static Screen screen = {0};

typedef struct
{
    bool capture;
    char *data;
    size_t len;
    size_t capacity;
} Frame;

static Frame frame = {0};

static void restore_console(void)
{
    if (console.input != NULL && console.input != INVALID_HANDLE_VALUE) {
        if (!SetConsoleMode(console.input, console.original_input_mode)) {
            printf("Cleanup failed at SetConsoleMode for stdin, the terminal may be left in a bad state\n");
        }
    }

    if (console.output != NULL && console.output != INVALID_HANDLE_VALUE) {
        if (!SetConsoleMode(console.output, console.original_output_mode)) {
            printf("Cleanup failed at SetConsoleMode for stdout, the terminal may be left in a bad state\n");
        }

        if (!SetConsoleActiveScreenBuffer(console.output)) {
            printf("Cleanup failed at SetConsoleActiveScreenBuffer for stdout, the terminal may be left in a bad state\n");
        }
    }

    if (screen.buffer != NULL && screen.buffer != INVALID_HANDLE_VALUE) {
        DWORD written = 0;
        if (!WriteFile(screen.buffer, VT_LEAVE_ALT_SCREEN, strlen(VT_LEAVE_ALT_SCREEN), &written, NULL)) {
            DWORD last_err = GetLastError();
            printf("An Error occured: WriteFile failed\nLast err: %lu\n", last_err);
        }

        if (!CloseHandle(screen.buffer)) {
            printf("Cleanup failed at CloseHandle for the screen buffer, the terminal may be left in a bad state\n");
        }
    }
}

static LONG crash_handler(struct _EXCEPTION_POINTERS *ex)
{
    (void)ex;
    printf("crash_handler triggered\n");
    restore_console();
    return EXCEPTION_EXECUTE_HANDLER;
}

static void console_init(void)
{
    console.input = GetStdHandle(STD_INPUT_HANDLE);
    if (console.input == INVALID_HANDLE_VALUE) {
        fatal_error("GetStdHandle stdin");
    }

    console.output = GetStdHandle(STD_OUTPUT_HANDLE);
    if (console.output == INVALID_HANDLE_VALUE) {
        fatal_error("GetStdHandle stdout");
    }

    if (!GetConsoleMode(console.input, &console.original_input_mode)) {
        fatal_error("GetConsoleMode stdin");
    }

    if (!GetConsoleMode(console.output, &console.original_output_mode)) {
        fatal_error("GetConsoleMode stdout");
    }

    atexit(restore_console);
    SetUnhandledExceptionFilter(crash_handler);
}

static void screen_open(void)
{
    screen.buffer = CreateConsoleScreenBuffer(
        GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL,
        CONSOLE_TEXTMODE_BUFFER,
        NULL);
    if (screen.buffer == INVALID_HANDLE_VALUE) {
        fatal_error("CreateConsoleScreenBuffer");
    }

    if (!SetConsoleActiveScreenBuffer(screen.buffer)) {
        fatal_error("SetConsoleActiveScreenBuffer");
    }
}

static void console_enable_raw_mode(void)
{
    DWORD input_mode = console.original_input_mode;
    input_mode &= ~(ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT | ENABLE_PROCESSED_INPUT);
    input_mode |= (ENABLE_VIRTUAL_TERMINAL_INPUT | ENABLE_WINDOW_INPUT);
    if (!SetConsoleMode(console.input, input_mode)) {
        fatal_error("SetConsoleMode stdin");
    }

    DWORD output_mode = console.original_output_mode;
    output_mode |= (ENABLE_VIRTUAL_TERMINAL_PROCESSING | DISABLE_NEWLINE_AUTO_RETURN);
    if (!SetConsoleMode(screen.buffer, output_mode)) {
        fatal_error("SetConsoleMode screen buffer");
    }
}

void screen_update_size(void)
{
    struct _CONSOLE_SCREEN_BUFFER_INFO buffer_info = {0};
    if (!GetConsoleScreenBufferInfo(screen.buffer, &buffer_info)) {
        fatal_error("GetConsoleScreenBufferInfo");
    }

    screen.rows = buffer_info.srWindow.Bottom - buffer_info.srWindow.Top + 1;
    screen.cols = buffer_info.srWindow.Right - buffer_info.srWindow.Left + 1;
}

void terminal_init(void)
{
    console_init();
    screen_open();
    console_enable_raw_mode();

    terminal_write(VT_CLEAR_SCREEN, strlen(VT_CLEAR_SCREEN));
    terminal_write(VT_CURSOR_HOME, strlen(VT_CURSOR_HOME));

    screen_update_size();
    terminal_write(VT_ENTER_ALT_SCREEN, strlen(VT_ENTER_ALT_SCREEN));
}

HANDLE terminal_input_handle(void)
{
    return console.input;
}

int terminal_rows(void)
{
    return screen.rows;
}

int terminal_cols(void)
{
    return screen.cols;
}

void terminal_write(const char *data, size_t len)
{
    if (len == 0) return;

    if (frame.capture) {
        char *grown = memory_reserve(frame.data, &frame.capacity, frame.len + len, sizeof(*frame.data));
        if (grown == NULL) fatal_error("memory_reserve");
        frame.data = grown;
        memcpy(frame.data + frame.len, data, len);
        frame.len += len;
        return;
    }

    DWORD written = 0;
    if (!WriteFile(screen.buffer, data, (DWORD)len, &written, NULL)) {
        fatal_error("WriteFile");
    }
}

void terminal_begin_frame(void)
{
    frame.len = 0;
    frame.capture = true;
}

void terminal_end_frame(void)
{
    frame.capture = false;
    if (frame.len == 0) return;

    DWORD written = 0;
    if (!WriteFile(screen.buffer, frame.data, (DWORD)frame.len, &written, NULL)) {
        fatal_error("WriteFile");
    }
}

void terminal_write_clipped(const char *data, size_t len)
{
    size_t to_write = len > (size_t)screen.cols ? (size_t)screen.cols : len;
    terminal_write(data, to_write);
}

void terminal_move_cursor(size_t row, size_t col)
{
    size_t max_row = screen.rows > 0 ? (size_t)screen.rows : 1;
    size_t max_col = screen.cols > 0 ? (size_t)screen.cols : 1;

    row += 1;
    col += 1;

    if (row > max_row) row = max_row;
    if (col > max_col) col = max_col;

    char sequence[32];
    snprintf(sequence, sizeof(sequence), VT_ESC "[%zu;%zuH", row, col);
    terminal_write(sequence, strlen(sequence));
}

void terminal_erase_line_right(void)
{
    terminal_write(VT_ERASE_LINE_RIGHT, strlen(VT_ERASE_LINE_RIGHT));
}
