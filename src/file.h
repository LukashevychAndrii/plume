#pragma once

#include <stdbool.h>
#include <stddef.h>

typedef struct
{
    size_t length;
    size_t capacity;
    char *data;
} String;

typedef struct
{
    size_t count;
    size_t capacity;
    String *items;
} LineList;

bool file_read_lines(const char *path, LineList *lines);
const char *file_base_name(const char *path);
bool line_list_insert(LineList *list, size_t index, const String *line);
bool string_insert(String *string, char to_insert, size_t offset);
bool string_remove(String *string, size_t offset);
bool string_split(String *string, size_t offset, String *new_string);
bool string_merge(String *string, String *prev_string);
void string_drop(LineList *list, size_t index);
bool string_full_join(String *string, LineList *lines);
bool file_write_lines(const char *path, const String *string);
