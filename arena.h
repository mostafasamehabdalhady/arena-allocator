#ifndef ARENA_H
#define ARENA_H

#include <stddef.h>

typedef struct {
    unsigned char *buffer;
    size_t capacity;
    size_t offset;
} Arena;

typedef struct {
    size_t offset;
    const Arena *owner;
} ArenaMark;

int arena_init(Arena *arena, size_t capacity);
void *arena_alloc(Arena *arena, size_t size, size_t alignment);
void arena_reset(Arena *arena);
void arena_destroy(Arena *arena);

size_t arena_used(const Arena *arena);
size_t arena_remaining(const Arena *arena);

ArenaMark arena_mark(const Arena *arena);
int arena_rewind(Arena *arena, ArenaMark mark);

#endif