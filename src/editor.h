#pragma once

#include <stddef.h>

typedef struct
{
    size_t cursor_row;
    size_t cursor_col;
    size_t first_row;
    size_t first_col;
} View;
