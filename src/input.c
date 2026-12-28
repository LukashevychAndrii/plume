#include <stdio.h>
#include <winerror.h>

#include "error.h"
#include "input.h"

#define VT_CSI '['

static int read_input_char(HANDLE input)
{
    struct _INPUT_RECORD record = {0};
    DWORD records_read = 0;

    if (!ReadConsoleInputW(input, &record, 1, &records_read)) {
        return KEY_ERROR;
    }
    return record.Event.KeyEvent.uChar.UnicodeChar;
}

// TODO Home, End, Delete and the page keys
static int read_escape_sequence(HANDLE input)
{
    int c = read_input_char(input);
    if (c == KEY_ERROR) return KEY_ERROR;
    if (c != VT_CSI) { // TODO ALT + ...
        printf("read_escape_sequence detected non CSI value\n");
        return KEY_NONE;
    }

    int key = KEY_NONE;
    c = read_input_char(input);
    switch (c) {
        case 'A':
            key = KEY_ARROW_UP;
            break;
        case 'B':
            key = KEY_ARROW_DOWN;
            break;
        case 'C':
            key = KEY_ARROW_RIGHT;
            break;
        case 'D':
            key = KEY_ARROW_LEFT;
            break;
        case '3':
            c = read_input_char(input);
            if (c != '~') return KEY_NONE;
            key = KEY_DELETE;
            break;
        default:
            return KEY_NONE;
    }

    printf("Result of read_escape_sequence: %i\n", key);
    return key;
}

int input_read_key(HANDLE input)
{
    DWORD wait = WaitForSingleObject(input, 100);
    if (wait == WAIT_FAILED) {
        fatal_error("WaitForSingleObject");
    }

    if (wait == WAIT_TIMEOUT) {
        return KEY_NONE;
    }
    
    struct _INPUT_RECORD record = {0};
    DWORD records_read = 0;
    if (!ReadConsoleInputW(input, &record, 1, &records_read)) {
        return KEY_ERROR;
    }
    
    if (record.EventType == WINDOW_BUFFER_SIZE_EVENT) {
        return KEY_RESIZE;
    }

    if (record.EventType != KEY_EVENT || !record.Event.KeyEvent.bKeyDown) {
        return KEY_NONE;
    }
    

    WCHAR c = record.Event.KeyEvent.uChar.UnicodeChar;
    DWORD pending_events = 0;
    GetNumberOfConsoleInputEvents(input, &pending_events);

    printf("Current char u: %u and num of events: %lu\n", c, pending_events);

    if (c != KEY_ESCAPE) return c;

    if (pending_events == 0) {
        printf("just escape\n");
        return KEY_ESCAPE;
    }
    return read_escape_sequence(input);
}
