#include "arena.h"

#include <stdint.h>
#include <stdlib.h>

int arena_init(Arena *arena, size_t capacity) {
    if (arena == NULL) {
        return 0;
    }

    arena->buffer = NULL;
    arena->capacity = 0;
    arena->offset = 0;

    if (capacity == 0) {
        return 0;
    }

    arena->buffer = malloc(capacity);
    if (arena->buffer == NULL) {
        return 0;
    }

    arena->capacity = capacity;
    return 1;
}

void *arena_alloc(Arena *arena, size_t size, size_t alignment) {
    if (arena == NULL ||
        arena->buffer == NULL ||
        arena->offset > arena->capacity ||
        size == 0 ||
        alignment == 0 ||
        (alignment & (alignment - 1)) != 0) {
        return NULL;
    }

    uintptr_t address = (uintptr_t)(arena->buffer + arena->offset);

    size_t padding =
        (alignment - (address & (alignment - 1))) & (alignment - 1);

    size_t available = arena->capacity - arena->offset;

    if (padding > available || size > available - padding) {
        return NULL;
    }

    void *result = arena->buffer + arena->offset + padding;
    arena->offset += padding + size;

    return result;
}

void arena_reset(Arena *arena) {
    if (arena != NULL) {
        arena->offset = 0;
    }
}

void arena_destroy(Arena *arena) {
    if (arena == NULL) {
        return;
    }

    free(arena->buffer);
    arena->buffer = NULL;
    arena->capacity = 0;
    arena->offset = 0;
}

size_t arena_used(const Arena *arena) {
    return arena == NULL ? 0 : arena->offset;
}

size_t arena_remaining(const Arena *arena) {
    if (arena == NULL || arena->offset > arena->capacity) {
        return 0;
    }

    return arena->capacity - arena->offset;
}

ArenaMark arena_mark(const Arena *arena) {
    ArenaMark mark = {0, NULL};

    if (arena != NULL && arena->buffer != NULL) {
        mark.offset = arena->offset;
        mark.owner = arena;
    }

    return mark;
}

int arena_rewind(Arena *arena, ArenaMark mark) {
    if (arena == NULL ||
        arena->buffer == NULL ||
        mark.owner != arena ||
        mark.offset > arena->offset) {
        return 0;
    }

    arena->offset = mark.offset;
    return 1;
}