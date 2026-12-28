#pragma once

#include <stddef.h>

void *memory_reserve(void *data, size_t *capacity, size_t needed, size_t item_size);
