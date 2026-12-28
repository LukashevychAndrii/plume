#pragma once

#include <stddef.h>
#include <windows.h>

void screen_update_size(void);
void terminal_init(void);
HANDLE terminal_input_handle(void);
int terminal_rows(void);
int terminal_cols(void);
void terminal_write(const char *data, size_t len);
void terminal_write_clipped(const char *data, size_t len);
void terminal_begin_frame(void);
void terminal_end_frame(void);
void terminal_move_cursor(size_t row, size_t col);
void terminal_erase_line_right(void);
