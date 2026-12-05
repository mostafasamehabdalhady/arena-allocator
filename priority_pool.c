#include "priority_pool.h"

#include <stdint.h>
#include <stdlib.h>

#define NO_BLOCK ((size_t)-1)

enum {
    CLASS_LOW = 0,
    CLASS_MEDIUM = 1,
    CLASS_HIGH = 2
};

static size_t align_up(size_t value, size_t alignment) {
    size_t remainder = value % alignment;

    if (remainder == 0) {
        return value;
    }

    return value + (alignment - remainder);
}

static void push_free_block(
    PriorityPool *pool,
    size_t index,
    unsigned char block_class
) {
    if (block_class == CLASS_LOW) {
        pool->next[index] = pool->low_head;
        pool->low_head = index;
        pool->low_free++;
    } else if (block_class == CLASS_MEDIUM) {
        pool->next[index] = pool->medium_head;
        pool->medium_head = index;
        pool->medium_free++;
    } else {
        pool->next[index] = pool->high_head;
        pool->high_head = index;
        pool->high_free++;
    }
}

static size_t pop_free_block(PriorityPool *pool, unsigned char block_class) {
    size_t index;

    if (block_class == CLASS_LOW) {
        if (pool->low_head == NO_BLOCK) {
            return NO_BLOCK;
        }

        index = pool->low_head;
        pool->low_head = pool->next[index];
        pool->low_free--;
    } else if (block_class == CLASS_MEDIUM) {
        if (pool->medium_head == NO_BLOCK) {
            return NO_BLOCK;
        }

        index = pool->medium_head;
        pool->medium_head = pool->next[index];
        pool->medium_free--;
    } else {
        if (pool->high_head == NO_BLOCK) {
            return NO_BLOCK;
        }

        index = pool->high_head;
        pool->high_head = pool->next[index];
        pool->high_free--;
    }

    return index;
}

int priority_pool_init(
    PriorityPool *pool,
    size_t block_size,
    size_t low_blocks,
    size_t medium_blocks,
    size_t high_blocks
) {
    if (pool == NULL) {
        return 0;
    }

    pool->buffer = NULL;
    pool->next = NULL;
    pool->in_use = NULL;
    pool->block_class = NULL;

    pool->block_size = 0;
    pool->stride = 0;
    pool->total_blocks = 0;

    pool->low_count = 0;
    pool->medium_count = 0;
    pool->high_count = 0;

    pool->low_free = 0;
    pool->medium_free = 0;
    pool->high_free = 0;

    pool->low_head = NO_BLOCK;
    pool->medium_head = NO_BLOCK;
    pool->high_head = NO_BLOCK;

    if (block_size == 0 ||
        low_blocks > SIZE_MAX - medium_blocks ||
        low_blocks + medium_blocks > SIZE_MAX - high_blocks) {
        return 0;
    }

    size_t total = low_blocks + medium_blocks + high_blocks;
    if (total == 0) {
        return 0;
    }

    size_t alignment = _Alignof(max_align_t);

    if (block_size > SIZE_MAX - (alignment - 1)) {
        return 0;
    }

    size_t stride = align_up(block_size, alignment);

    if (total > SIZE_MAX / stride ||
        total > SIZE_MAX / sizeof(size_t)) {
        return 0;
    }

    pool->buffer = malloc(total * stride);
    pool->next = malloc(total * sizeof(size_t));
    pool->in_use = calloc(total, sizeof(unsigned char));
    pool->block_class = malloc(total * sizeof(unsigned char));

    if (pool->buffer == NULL ||
        pool->next == NULL ||
        pool->in_use == NULL ||
        pool->block_class == NULL) {
        priority_pool_destroy(pool);
        return 0;
    }

    pool->block_size = block_size;
    pool->stride = stride;
    pool->total_blocks = total;

    pool->low_count = low_blocks;
    pool->medium_count = medium_blocks;
    pool->high_count = high_blocks;

    for (size_t i = 0; i < total; i++) {
        unsigned char block_class;

        if (i < low_blocks) {
            block_class = CLASS_LOW;
        } else if (i < low_blocks + medium_blocks) {
            block_class = CLASS_MEDIUM;
        } else {
            block_class = CLASS_HIGH;
        }

        pool->block_class[i] = block_class;
        push_free_block(pool, i, block_class);
    }

    return 1;
}

void *priority_pool_alloc(PriorityPool *pool, int priority) {
    if (pool == NULL ||
        pool->buffer == NULL ||
        priority < PRIORITY_MIN ||
        priority > PRIORITY_MAX) {
        return NULL;
    }

    size_t index = NO_BLOCK;

    if (priority >= 8) {
        index = pop_free_block(pool, CLASS_HIGH);
        if (index == NO_BLOCK) {
            index = pop_free_block(pool, CLASS_MEDIUM);
        }
        if (index == NO_BLOCK) {
            index = pop_free_block(pool, CLASS_LOW);
        }
    } else if (priority >= 4) {
        index = pop_free_block(pool, CLASS_MEDIUM);
        if (index == NO_BLOCK) {
            index = pop_free_block(pool, CLASS_LOW);
        }
    } else {
        index = pop_free_block(pool, CLASS_LOW);
    }

    if (index == NO_BLOCK) {
        return NULL;
    }

    pool->in_use[index] = 1;
    return pool->buffer + (index * pool->stride);
}

int priority_pool_free(PriorityPool *pool, void *pointer) {
    if (pool == NULL || pool->buffer == NULL || pointer == NULL) {
        return 0;
    }

    uintptr_t base = (uintptr_t)pool->buffer;
    uintptr_t address = (uintptr_t)pointer;

    if (address < base) {
        return 0;
    }

    uintptr_t difference = address - base;

    if (difference % pool->stride != 0) {
        return 0;
    }

    size_t index = (size_t)(difference / pool->stride);

    if (index >= pool->total_blocks || !pool->in_use[index]) {
        return 0;
    }

    pool->in_use[index] = 0;
    push_free_block(pool, index, pool->block_class[index]);
    return 1;
}

size_t priority_pool_available(const PriorityPool *pool, int priority) {
    if (pool == NULL ||
        priority < PRIORITY_MIN ||
        priority > PRIORITY_MAX) {
        return 0;
    }

    if (priority >= 8) {
        return pool->high_free + pool->medium_free + pool->low_free;
    }

    if (priority >= 4) {
        return pool->medium_free + pool->low_free;
    }

    return pool->low_free;
}

void priority_pool_destroy(PriorityPool *pool) {
    if (pool == NULL) {
        return;
    }

    free(pool->buffer);
    free(pool->next);
    free(pool->in_use);
    free(pool->block_class);

    pool->buffer = NULL;
    pool->next = NULL;
    pool->in_use = NULL;
    pool->block_class = NULL;

    pool->block_size = 0;
    pool->stride = 0;
    pool->total_blocks = 0;

    pool->low_count = 0;
    pool->medium_count = 0;
    pool->high_count = 0;

    pool->low_free = 0;
    pool->medium_free = 0;
    pool->high_free = 0;

    pool->low_head = NO_BLOCK;
    pool->medium_head = NO_BLOCK;
    pool->high_head = NO_BLOCK;
}