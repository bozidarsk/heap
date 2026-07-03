#ifndef HEAP_H
#define HEAP_H

#include <stddef.h>

void heap_initialize(void* start, size_t size);
void* heap_alloc(size_t size);
void heap_free(void* ptr);

#endif
