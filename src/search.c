#include <stdlib.h>
#include <string.h>

#include "search.h"
#include "memory.h"

SearchBuffer sbuffer = {0};

static bool find_inside_string(const String *str, const String *to_find, size_t offset, size_t *byte_offset)
{
    if (to_find->length == 0) return false;

    while (offset <= str->length && to_find->length <= str->length - offset) {
        size_t candidates = str->length - offset - to_find->length + 1;
        const char *found = memchr(str->data + offset, to_find->data[0], candidates);
        if (found == NULL) return false;

        size_t position = (size_t)(found - str->data);
        if (memcmp(found, to_find->data, to_find->length) == 0) {
            *byte_offset = position;
            return true;
        }
        offset = position + 1;
    }

    return false;
}

bool handle_search_start(const LineList *list, const String *to_find)
{
    handle_search_stop();

    for (size_t row = 0; row < list->count; row++) {
        size_t offset = 0;
        size_t byte_offset = 0;
        while (find_inside_string(&list->items[row], to_find, offset, &byte_offset)) {
            SearchElement *data = memory_reserve(sbuffer.data, &sbuffer.capacity, sbuffer.length + 1, sizeof(*data));
            if (data == NULL) return false;
            sbuffer.data = data;
            sbuffer.data[sbuffer.length++] = (SearchElement){ .row = row, .byte_offset = byte_offset };
            offset = byte_offset + to_find->length;
        }
    }
    sbuffer.needl_length = to_find->length;
    return sbuffer.length > 0;
}

void handle_search_stop(void)
{
    free(sbuffer.data);
    sbuffer = (SearchBuffer){0};
}

static size_t line_rendered_col(const String *line, size_t byte_offset)
{
    size_t col = 0;
    for (size_t i = 0; i < line->length && i < byte_offset; i++) {
        col += line->data[i] == '\t' ? 4 - (col % 4) : 1;
    }
    return col;
}

void search_jump_to_current(View *view, const LineList *lines, size_t rows, size_t max_col)
{
    if (sbuffer.length == 0 || rows == 0) return;
    SearchElement match = sbuffer.data[sbuffer.current];
    if (match.row >= lines->count) return;

    size_t last_row = rows - 1;
    if (match.row < view->first_row) {
        view->first_row = match.row;
        view->cursor_row = 0;
    } else if (match.row >= view->first_row + rows) {
        view->first_row = match.row - last_row;
        view->cursor_row = last_row;
    } else {
        view->cursor_row = match.row - view->first_row;
    }

    size_t abs_col = line_rendered_col(&lines->items[match.row], match.byte_offset);
    if (abs_col < view->first_col) view->first_col = abs_col;
    if (abs_col - view->first_col > max_col) view->first_col = abs_col - max_col;
    view->cursor_col = abs_col - view->first_col;
}
