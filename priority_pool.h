#ifndef PRIORITY_POOL_H
#define PRIORITY_POOL_H

#include <stddef.h>

#define PRIORITY_MIN 1
#define PRIORITY_MAX 10

typedef struct {
    unsigned char *buffer;
    size_t block_size;
    size_t stride;
    size_t total_blocks;

    size_t low_count;
    size_t medium_count;
    size_t high_count;

    size_t low_free;
    size_t medium_free;
    size_t high_free;

    size_t low_head;
    size_t medium_head;
    size_t high_head;

    size_t *next;
    unsigned char *in_use;
    unsigned char *block_class;
} PriorityPool;

int priority_pool_init(
    PriorityPool *pool,
    size_t block_size,
    size_t low_blocks,
    size_t medium_blocks,
    size_t high_blocks
);

void *priority_pool_alloc(PriorityPool *pool, int priority);
int priority_pool_free(PriorityPool *pool, void *pointer);
void priority_pool_destroy(PriorityPool *pool);

size_t priority_pool_available(const PriorityPool *pool, int priority);

#endif
