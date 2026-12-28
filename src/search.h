#pragma once

#include <windows.h>
#include <stdbool.h>
#include "file.h"
#include "editor.h"

typedef struct {
    size_t row;
    size_t byte_offset;
} SearchElement;

typedef struct {
    SearchElement *data;
    size_t length;
    size_t capacity;
    size_t current;
    size_t needl_length;
} SearchBuffer;

extern SearchBuffer sbuffer;

bool handle_search_start(const LineList *list, const String *to_find);
void handle_search_stop(void);
void search_jump_to_current(View *view, const LineList *lines, size_t rows, size_t max_col);
