#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <windows.h>
#include <stdlib.h>

#include "error.h"
#include "file.h"
#include "input.h"
#include "terminal.h"
#include "memory.h"
#include "editor.h"
#include "search.h"
#include "syntax.h"

#define WELCOME_MSG "WELCOME"
#define VT_HIGHLIGHT "\x1b[7m"
#define VT_RESET "\x1b[0m"

static const ULONGLONG MESSAGE_DURATION_MS = 5000;

typedef struct
{
    LineList lines;
    const char *file_name;
    char *file_path;
    int line_number_width;
    bool modified;
    SyntaxList syntax;
} Document;

typedef struct
{
    char text[32];
    ULONGLONG shown_at;
    BOOL has_msg;
} Message;

Document doc = {0};
View view = {0};
Message msg = {0};

void handle_key(int key);

void document_load(const char *file_path)
{
    size_t file_path_size = strlen(file_path) + 1;
    char *tmp = malloc(file_path_size);
    if (tmp == NULL) fatal_error("malloc");
    memcpy(tmp, file_path, file_path_size);
    doc.file_path = tmp;
    
    const char *base_name = file_base_name(doc.file_path);
    if (base_name == NULL) fatal_error("file_base_name");
    doc.file_name = base_name;

    if (!file_read_lines(file_path, &doc.lines)) fatal_error("file_read_lines");
    doc.line_number_width = snprintf(NULL, 0, "%zu", doc.lines.count);
}

int gutter_width(void)
{
    return doc.line_number_width + 1;
}

size_t text_rows(void)
{
    int rows = terminal_rows() - 2;
    return rows > 0 ? (size_t)rows : 0;
}

size_t last_text_row(void)
{
    size_t rows = text_rows();
    return rows > 0 ? rows - 1 : 0;
}

size_t last_text_col(void)
{
    int cols = terminal_cols() - gutter_width() - 1;
    return cols > 0 ? (size_t)cols : 0;
}

size_t cursor_doc_row(void)
{
    return view.first_row + view.cursor_row;
}

String *cursor_line(void)
{
    return &doc.lines.items[cursor_doc_row()];
}

size_t line_rendered_width(const String *line)
{
    size_t col = 0;
    for (size_t i = 0; i < line->length; i++) {
        if (line->data[i] == '\t') {
            col += 4 - (col % 4);
        } else col++;
    }
    return col;
}

size_t line_byte_offset(const String *line, size_t abs_col)
{
    size_t col = 0;
    for (size_t i = 0; i < line->length; i++) {
        size_t width = line->data[i] == '\t' ? 4 - (col % 4) : 1;
        if (col + width > abs_col) return i;
        col += width;
    }
    return line->length;
}

size_t line_last_col(const String *line)
{
    return line_rendered_width(line);
}


void draw_welcome_message()
{
    size_t msg_len = strlen(WELCOME_MSG);
    terminal_move_cursor(text_rows() / 2, (terminal_cols() - msg_len) / 2);
    terminal_write_clipped(WELCOME_MSG, strlen(WELCOME_MSG));
}

void draw_status_line()
{
    int cols = terminal_cols();
    char status[cols + 1];
    int left_size = snprintf(status, sizeof(status), "%zu|%zu", doc.lines.count, cursor_doc_row() + 1);
    if (left_size < cols && (size_t)(cols - left_size) >= strlen(doc.file_name)) {
        snprintf(status + left_size, sizeof(status) - left_size, "%*s", cols - left_size, doc.file_name);
    }
    
    terminal_erase_line_right();
    terminal_write(status, strlen(status));
}

BOOL message_expired()
{
    return msg.has_msg && GetTickCount64() >= msg.shown_at + MESSAGE_DURATION_MS;
}

void message_set(const char *text, size_t len)
{
    size_t copy_len = len < sizeof(msg.text) - 1 ? len : sizeof(msg.text) - 1;
    memcpy(msg.text, text, copy_len);
    msg.text[copy_len] = '\0';
    msg.has_msg = true;
    msg.shown_at = GetTickCount64();
}

void message_unset()
{
    msg.has_msg = FALSE;
    msg.text[0] = '\0';
}

void draw_message_line()
{
    int cols = terminal_cols();
    char message[cols + 1];
    message[0] = '\0';
    char *fallback_msg = "No message.";

    if (message_expired()) {
        message_unset();
    } 

    if (msg.has_msg) {
        snprintf(message, sizeof(message), "%s at %llu", msg.text, msg.shown_at);
    } else if (cols > (int) strlen(fallback_msg)) {
        snprintf(message, sizeof(message), "%s", fallback_msg);
    }

    terminal_erase_line_right();
    terminal_write(message, strlen(message));
}

static void draw_append(char **out, size_t *capacity, size_t *len, const char *data, size_t n)
{
    char *grown = memory_reserve(*out, capacity, *len + n, sizeof(**out));
    if (grown == NULL) fatal_error("memory_reserve");
    *out = grown;
    memcpy(*out + *len, data, n);
    *len += n;
}

void draw_line_text(const String *line, const SyntaxRow *syntax_row, size_t doc_row)
{
    int width = terminal_cols() - gutter_width();
    if (width < 1) return;
    
    bool *search_matches = NULL;
    if (sbuffer.length > 0 && sbuffer.needl_length > 0 && line->length > 0) {
        search_matches = calloc(line->length, sizeof(*search_matches));
        if (search_matches == NULL) fatal_error("calloc");
        for (size_t k = 0; k < sbuffer.length; k++) {
            if (sbuffer.data[k].row != doc_row) continue;
            size_t start = sbuffer.data[k].byte_offset;
            size_t end = start + sbuffer.needl_length;
            for (size_t j = start; j < end && j < line->length; j++) {
                search_matches[j] = true;
            }
        }
    }

    char *out = NULL;
    size_t out_len = 0;
    size_t out_cap = 0;
    size_t col = 0;
    bool is_search = false;
    Syntax current_syntax = SYNTAX_DEFAULT;

    for (size_t i = 0; i < line->length; i++) {
        size_t spaces = line->data[i] == '\t' ? 4 - (col % 4) : 1;
        bool marked = search_matches != NULL && search_matches[i];
        for (size_t s = 0; s < spaces; s++, col++) {
            if (col < view.first_col || col - view.first_col >= (size_t)width) continue;

            if (marked && !is_search) {
                current_syntax = SYNTAX_DEFAULT;
                draw_append(&out, &out_cap, &out_len, VT_RESET, strlen(VT_RESET));
                draw_append(&out, &out_cap, &out_len, VT_HIGHLIGHT, strlen(VT_HIGHLIGHT));
                is_search = true;
            } else if (!marked && is_search) {
                draw_append(&out, &out_cap, &out_len, VT_RESET, strlen(VT_RESET));
                is_search = false;
            } 
            
            if (!marked && !is_search) {
                Syntax wanted = syntax_row->items[i];
                if (wanted != current_syntax) {
                    const char *sequence = syntax_vt_sequence(wanted);
                    if (sequence == NULL) {
                        draw_append(&out, &out_cap, &out_len, VT_RESET, strlen(VT_RESET));
                    } else {
                        draw_append(&out, &out_cap, &out_len, sequence, strlen(sequence));
                    }
                    current_syntax = wanted;
                }
            }
            
            char c = line->data[i] == '\t' ? ' ' : line->data[i];
            draw_append(&out, &out_cap, &out_len, &c, 1);
        }
    }
    draw_append(&out, &out_cap, &out_len, VT_RESET, strlen(VT_RESET));

    terminal_write(out, out_len);
    free(out);
    free(search_matches);
}


void draw_screen()
{
    terminal_begin_frame();

    for (size_t row = 0; row < text_rows(); row++) {
        terminal_move_cursor(row, 0);
        size_t doc_row = view.first_row + row;
        terminal_erase_line_right();
        if (doc_row < doc.lines.count) {
            char line_number[64];
            snprintf(line_number, sizeof(line_number), "%-*zu ", doc.line_number_width, doc_row + 1);
            terminal_write(line_number, strlen(line_number));
            String *line = &doc.lines.items[doc_row];
            SyntaxRow *syntax_row = &doc.syntax.rows[doc_row];
            draw_line_text(line, syntax_row, doc_row);
        } else {
            terminal_write("~", 1);
        }
    }

    terminal_move_cursor(text_rows(), 0);
    draw_status_line();
    terminal_move_cursor(text_rows() + 1, 0);
    draw_message_line();

    terminal_move_cursor(view.cursor_row, gutter_width() + view.cursor_col);
    terminal_end_frame();
}

void clamp_cursor_to_line(void)
{
    size_t last = line_last_col(cursor_line());
    size_t abs = view.first_col + view.cursor_col;

    if (abs > last) abs = last;
    if (view.first_col > abs) view.first_col = abs;

    size_t visible = last_text_col();
    if (abs - view.first_col > visible)
        view.first_col = abs - visible;
    view.cursor_col = abs - view.first_col;
}

void cursor_move_up(void)
{
    if (view.cursor_row == 0) {
        if (view.first_row == 0) return;
        view.first_row--;
    } else {
        view.cursor_row--;
    }
    clamp_cursor_to_line();
}

void cursor_to_line_end(void)
{
    size_t last = line_last_col(cursor_line());
    size_t visible = last_text_col();
    view.first_col = last > visible ? last - visible : 0;
    view.cursor_col = last - view.first_col;
}

void cursor_move_left(void)
{
    if (view.cursor_col > 0) {
        view.cursor_col--;
        return;
    }
    if (view.first_col > 0) {
        view.first_col--;
        return;
    }
    if (view.cursor_row > 0 || view.first_row > 0) {
        cursor_move_up();
        cursor_to_line_end();
    } else {
        view.cursor_col = 0;
    }
}


void cursor_move_right(void)
{
    if (view.first_col + view.cursor_col >= line_last_col(cursor_line())) {
        return;
    }

    if (view.cursor_col < last_text_col()) {
        view.cursor_col++;
        return;
    }
    if (view.first_col < line_rendered_width(cursor_line())) {
        view.first_col++;
        return;
    }

    if (view.cursor_row < last_text_row()) {
        view.cursor_row++;
        view.cursor_col = 0;
    } else
        view.cursor_col = last_text_col();
}

void cursor_move_down(void)
{
    if (view.first_row + view.cursor_row + 1 >= doc.lines.count) return;

    if (view.cursor_row == last_text_row()) {
        view.first_row++;
    } else {
        view.cursor_row++;
    }
    clamp_cursor_to_line();
}

bool document_save(const String *path)
{
    String to_write = {0};
    if (!string_full_join(&to_write, &doc.lines)) {
        fatal_error("string_full_join");
    }

    char *terminated_path = malloc(path->length + 1);
    if (terminated_path == NULL) fatal_error("malloc");
    memcpy(terminated_path, path->data, path->length);
    terminated_path[path->length] = '\0';

    bool ok = file_write_lines(terminated_path, &to_write);
    free(terminated_path);
    free(to_write.data);
    return ok;
}

String document_file_path(void)
{
    String path = {0};
    path.data = doc.file_path;
    path.length = strlen(doc.file_path);
    path.capacity = path.length;
    return path;
}

void document_set_file_path(const String *path)
{
    char *terminated_path = malloc(path->length + 1);
    if (terminated_path == NULL) fatal_error("malloc");
    memcpy(terminated_path, path->data, path->length);
    terminated_path[path->length] = '\0';

    free(doc.file_path);
    doc.file_path = terminated_path;
    doc.file_name = file_base_name(doc.file_path);
}

StatusLineCommand status_line_parse_command(const String *string, String *argument)
{
    *argument = (String){0};

    if (string->length == 0 || string->data == NULL) return STATUS_LINE_UNKNOWN;

    const char *split = memchr(string->data, ' ', string->length);
    size_t command_len = split == NULL ? string->length : (size_t)(split - string->data);
    if (split != NULL) {
        argument->data = (char *)split + 1;
        argument->length = string->length - command_len - 1;
        argument->capacity = argument->length;
    }

    if (command_len == 4 && memcmp(string->data, "save", 4) == 0) {
        return argument->length == 0 ? STATUS_LINE_SAVE_TO_CURRENT_FILE : STATUS_LINE_SAVE_FILE;
    }
    if (command_len == 6 && memcmp(string->data, "search", 6) == 0) {
        return STATUS_LINE_SEARCH;
    }
    return STATUS_LINE_UNKNOWN;
}

void status_line_read()
{
    String status_line_string = {0};
    bool done = false;
    bool cancelled = false;
    

    draw_screen();
    terminal_move_cursor(text_rows() + 1, 0);
    terminal_erase_line_right();
    terminal_write(":", 1);
        
    while(!done) {
        int key = input_read_key(terminal_input_handle());
        
        switch (key) {
            case KEY_ERROR:
                fatal_error("input_read_key");
            case KEY_NONE:
                continue;
            case KEY_ESCAPE:
                cancelled = true;
                done = true;
                break;
            case KEY_BACKSPACE: {
                size_t offset = line_byte_offset(&status_line_string, status_line_string.length);
                if(!string_remove(&status_line_string, offset)) {
                    fatal_error("string_remove");
                }
                break;
            }
            case KEY_ENTER: {
                done = true;
                break;
            }
            case KEY_RESIZE:
                screen_update_size();
                draw_screen();
                terminal_move_cursor(text_rows() + 1, 0);
                terminal_erase_line_right();
                terminal_write(":", 1);
                break;
            default: {
                if (key >= 32 && key <= 126) {
                    size_t offset = line_byte_offset(&status_line_string, status_line_string.length);
                    if(!string_insert(&status_line_string, key, offset)) {
                        fatal_error("string_insert");
                    }
                }
            }
        }
        
        terminal_move_cursor(text_rows() + 1, 1);
        terminal_write(status_line_string.data, status_line_string.length);
        terminal_erase_line_right();
    }
    
    if (!cancelled) {
        String argument = {0};
        StatusLineCommand command = status_line_parse_command(&status_line_string, &argument);
        switch (command) {
            case STATUS_LINE_SAVE_TO_CURRENT_FILE: {
                String path = document_file_path();
                if (document_save(&path)) {
                    message_set("File saved", strlen("File saved"));
                    doc.modified = false;
                } else {
                    message_set("Write failed", strlen("Write failed"));
                }
                break;
            }
            case STATUS_LINE_SAVE_FILE: {
                if (document_save(&argument)) {
                    document_set_file_path(&argument);
                    message_set("File saved", strlen("File saved"));
                    doc.modified = false;
                } else {
                    message_set("Write failed", strlen("Write failed"));
                }
                break;
            }
            case STATUS_LINE_SEARCH: {
                if(!handle_search_start(&doc.lines, &argument)) {
                    message_set("Nothing found", strlen("Nothing found"));
                }
                
                size_t doc_row = cursor_doc_row();
                size_t cursor_byte = line_byte_offset(cursor_line(), view.first_col + view.cursor_col);
                sbuffer.current = 0;
                for (size_t k = 0; k < sbuffer.length; k++) {
                    if (sbuffer.data[k].row > doc_row ||
                        (sbuffer.data[k].row == doc_row && sbuffer.data[k].byte_offset >= cursor_byte)) {
                        sbuffer.current = k;
                        break;
                    }
                }
                search_jump_to_current(&view, &doc.lines, text_rows(), last_text_col());
                draw_screen();

                View view_bk = view;
                int passthrough = KEY_NONE;
                bool done = false;
                while (!done) {
                    int key = input_read_key(terminal_input_handle());
                    switch (key) {
                        case KEY_ERROR:
                            fatal_error("input_read_key");
                        case KEY_NONE:
                            continue;
                        case 'n':
                        case KEY_ARROW_DOWN:
                            sbuffer.current = (sbuffer.current + 1) % sbuffer.length;
                            search_jump_to_current(&view, &doc.lines, text_rows(), last_text_col());
                            draw_screen();
                            break;
                        case 'N':
                        case KEY_ARROW_UP:
                            sbuffer.current = sbuffer.current == 0 ? sbuffer.length - 1 : sbuffer.current - 1;
                            search_jump_to_current(&view, &doc.lines, text_rows(), last_text_col());
                            draw_screen();
                            break;
                        case KEY_ESCAPE:
                            view = view_bk;
                            handle_search_stop();
                            done = true;
                            break;
                        case KEY_ENTER:
                            done = true;
                            break;
                        case KEY_RESIZE:
                            screen_update_size();
                            draw_screen();
                            break;
                        default:
                            passthrough = key;
                            done = true;
                            break;
                    }
                }
                if (passthrough != KEY_NONE) {
                    handle_key(passthrough);
                }
                break;
            }
            case STATUS_LINE_UNKNOWN:
                message_set("Unknown command", strlen("Unknown command"));
                break;
            default:
                break;
        }
    }

    free(status_line_string.data);
}

void handle_key(int key)
{
    switch (key) {
        case KEY_ARROW_LEFT:
            cursor_move_left();
            break;
        case KEY_ARROW_UP:
            cursor_move_up();
            break;
        case KEY_ARROW_RIGHT:
            cursor_move_right();
            break;
        case KEY_ARROW_DOWN:
            cursor_move_down();
            break;
        case KEY_NONE:
            if (message_expired()) {
                break;
            }
            return;
        case KEY_ENTER:
            size_t offset = line_byte_offset(cursor_line(), view.first_col + view.cursor_col); 
            String new_string = {0};
            if(!string_split(cursor_line(), offset, &new_string)) {
                fatal_error("string_split");
            }
            if(!line_list_insert(&doc.lines, cursor_doc_row() + 1, &new_string)) {
                fatal_error("line_list_insert");
            }
            cursor_move_down();
            view.cursor_col = 0;
            doc.line_number_width = snprintf(NULL, 0, "%zu", doc.lines.count);
            break;
        case KEY_BACKSPACE: {
                size_t offset = line_byte_offset(cursor_line(), view.first_col + view.cursor_col);
                if(offset == 0) {
                    if (cursor_doc_row() == 0) break;
                    cursor_move_up();
                    cursor_to_line_end();
                    
                    String *cur = &doc.lines.items[cursor_doc_row() +1];
                    String *prev = cursor_line();
                    
                    if (!string_merge(cur, prev)) {
                        fatal_error("string_merge");
                    }
                    string_drop(&doc.lines, cursor_doc_row() + 1);
                    doc.line_number_width = snprintf(NULL, 0, "%zu", doc.lines.count);
                } else {
                    if(string_remove(cursor_line(), offset)) {
                        cursor_move_left();
                    }
                }
                break;
            }
        case KEY_DELETE: {
            size_t offset = line_byte_offset(cursor_line(), view.first_col + view.cursor_col);
            string_remove(cursor_line(), offset + 1);
            break;
        }
        case KEY_SAVE:
            if(!doc.modified) {
                message_set("Nothing to save", strlen("Nothing to save"));
                break;
            }

            String path = document_file_path();
            if(!document_save(&path)) {
                fatal_error("file_write_lines");
            }
            
            message_set("File saved", strlen("File saved"));
            doc.modified = false;
            
            break;
        case KEY_COLUMN:
            status_line_read();
            break;
        case KEY_RESIZE:
            break;
        default:
            if (key >= 32 && key <= 126) {
                size_t offset = line_byte_offset(cursor_line(), view.first_col + view.cursor_col);
                if(!string_insert(cursor_line(), key, offset)) {
                    fatal_error("string_insert");
                }
                cursor_move_right();
            } else {
                return;
            }
    }
    if (key == KEY_ENTER || key == KEY_BACKSPACE || key == KEY_DELETE ||
        (key != KEY_COLUMN && key >= 32 && key <= 126)) {
        handle_search_stop();
        doc.modified = true;
        if(!syntax_prepare_lines(&doc.syntax, &doc.lines)) {
            fatal_error("syntax_prepare_lines");
        }
    }
    draw_screen();
}

int main(int argc, char *argv[])
{
    if (argc < 2) fatal_error("File check");
    document_load(argv[1]);
    
    SyntaxList syntax_list = {0};
    doc.syntax = syntax_list;
    
    if(!syntax_prepare_lines(&doc.syntax, &doc.lines)) {
        fatal_error("syntax_prepare_lines");
    }

    terminal_init();
    draw_screen();

    bool dirty_quit = false;
    for (;;) {
        int key = input_read_key(terminal_input_handle());
        if (key == KEY_ERROR) fatal_error("input_read_key");
        if (key == KEY_RESIZE) screen_update_size();
        if (key == KEY_QUIT) {
            if (doc.modified) {
                if (dirty_quit == true) {
                    break;
                } else {
                    message_set("File unsaved, click again to close", strlen("File unsaved, click again to close"));
                    dirty_quit = true;
                    draw_screen();
                    continue;
                }
            } else {
                break;
            }
        }
        if (key != KEY_NONE) {
            dirty_quit = false;
        }
        handle_key(key);
    }

    printf("all fine\n");
}
