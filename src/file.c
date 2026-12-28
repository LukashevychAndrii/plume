#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "file.h"
#include "memory.h"

static bool line_list_ensure_room(LineList *list)
{
    String *items = memory_reserve(list->items, &list->capacity, list->count + 1, sizeof(*items));
    if (items == NULL) return false;
    list->items = items;
    return true;
}

static bool line_list_append(LineList *list, String line)
{
    if (!line_list_ensure_room(list)) return false;

    list->items[list->count] = line;
    list->count++;
    return true;
}

bool line_list_insert(LineList *list, size_t index, const String *line)
{
    if (!line_list_ensure_room(list)) return false;
    
    if (index > list->count) return false;
    
    memmove(list->items + index + 1, list->items + index, (list->count - index) *sizeof(String));
    
    list->items[index] = *line;
    list->count++;
    return true;
}

static bool string_ensure_room(String *string, size_t bytes_needed)
{
    char *data = memory_reserve(string->data, &string->capacity, string->length + bytes_needed, sizeof(*data));
    if (data == NULL) return false;
    string->data = data;
    return true;
}

static bool string_append(String *string, const char* data, size_t len)
{
    if (len == 0) {
        return true;
    }
    
    if(!string_ensure_room(string, len)) {
        return false;
    }
    
    memcpy(string->data + string->length, data, len);
    string->length += len;
    
    return true;
}

bool string_insert(String *string, char to_insert, size_t offset)
{
    if(!string_ensure_room(string, 1)) {
        return false;
    }
    
    char *data_with_offset = string->data + offset;
    
    memmove(data_with_offset + 1, data_with_offset, string->length - offset);
    
    string->data[offset] = to_insert;
    string->length++;
    
    return true;
}

bool string_remove(String *string, size_t offset)
{
    if (offset == 0 || offset > string->length) {
        return false;
    }
    char *data_with_offset = string->data + offset;
    memmove(data_with_offset - 1, data_with_offset, string->length - offset);
    string->length--;
    return true;
}

bool string_split(String *string, size_t offset, String *new_string)
{
    if (string->length < offset) {
        return false;
    }
    
    if (string->length == offset) {
        *new_string = (String){0};
        return true;
    }
    
    size_t new_string_len = string->length - offset;
    char *data = malloc(new_string_len);
    if (data == NULL) return false;
    memcpy(data, string->data + offset, new_string_len);
    
    new_string->data = data;
    new_string->length = new_string_len;
    new_string->capacity = new_string->length;
    
    string->length = offset;
    
    return true;
}

bool string_merge(String *string, String *prev_string)
{
    if (!string_append(prev_string, string->data, string->length)) {
        return false;
    }
    
    free(string->data);
    *string = (String){0};
    
    return true;
}

void string_drop(LineList *list, size_t index)
{
    if (index >= list->count) {
        return;
    }
    if (index + 1 < list->count) {
        memmove(&list->items[index], &list->items[index + 1], sizeof(String) * (list->count - index - 1));
    }
    list->count--;
}

bool string_full_join(String *string, LineList *lines)
{
    for (size_t i = 0; i < lines->count; i++)
    {
        String current_string = lines->items[i];
        if(!string_append(string, current_string.data, current_string.length)) {
            return false;
        }
        if(!string_append(string, "\n", 1)) {
            return false;
        }
    }
    
    return true;
}

bool file_read_lines(const char *path, LineList *lines)
{
    FILE *f = fopen(path, "r");
    if (f == NULL) return false;

    char chunk[128];

    String line = {0};
    bool found_eol = false;
    bool ok = true;

    while (ok && fgets(chunk, sizeof(chunk), f) != NULL) {
        size_t chunk_len = strlen(chunk);
        if (chunk_len > 0 && chunk[chunk_len - 1] == '\n') {
            found_eol = true;
            chunk_len--;
        }

        if (!string_append(&line, chunk, chunk_len)) {
            ok = false;
            break;
        }

        if (found_eol) {
            found_eol = false;
            ok = line_list_append(lines, line);
            line = (String){0};
        }
    }

    if (ok && line.data != NULL) {
        ok = line_list_append(lines, line);
    }

    fclose(f);
    return ok;
}

bool file_write_lines(const char *path, const String *string)
{
    FILE *f = fopen(path, "w");
    if (f == NULL) return false;
    
    bool ok = true;
    
    if (string->length > 0) {
        size_t written = fwrite(string->data, 1, string->length, f);
        if (written < string->length) {
            ok = false;
        }
    }
    fclose(f);
    return ok;
}

const char *file_base_name(const char *path)
{
    const char *last_backslash = strrchr(path, '\\');
    if (last_backslash == NULL) return path;
    return last_backslash + 1;
}
