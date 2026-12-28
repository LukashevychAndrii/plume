#include <stdint.h>
#include <stdlib.h>

#include "memory.h"

#define MEMORY_MIN_CAPACITY 16

void *memory_reserve(void *data, size_t *capacity, size_t needed, size_t item_size)
{
    if (needed <= *capacity) return data;

    size_t new_capacity = *capacity == 0 ? MEMORY_MIN_CAPACITY : *capacity;
    while (new_capacity < needed) {
        if (new_capacity > SIZE_MAX / 2) return NULL;
        new_capacity *= 2;
    }
    if (new_capacity > SIZE_MAX / item_size) return NULL;

    void *grown = realloc(data, new_capacity * item_size);
    if (grown == NULL) return NULL;

    *capacity = new_capacity;
    return grown;
}
