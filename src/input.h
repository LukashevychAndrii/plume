#pragma once

#include <windows.h>

typedef enum {
    KEY_ERROR = -1,
    KEY_NONE = 0,
    KEY_ESCAPE = 27,
    KEY_QUIT = 0x11,
    KEY_SAVE = 0x13,
    KEY_ARROW_UP = 0x10000,
    KEY_ARROW_DOWN,
    KEY_ARROW_LEFT,
    KEY_ARROW_RIGHT,
    KEY_BACKSPACE = 127,
    KEY_DELETE = 0x10004,
    KEY_RESIZE,
    KEY_ENTER = 13,
    KEY_COLUMN = 58
} Key;

typedef enum {
    STATUS_LINE_UNKNOWN,
    STATUS_LINE_SAVE_FILE,
    STATUS_LINE_SAVE_TO_CURRENT_FILE,
    STATUS_LINE_SEARCH,
    STATUS_LINE_QUIT
} StatusLineCommand;

int input_read_key(HANDLE input);
