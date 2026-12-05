#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#include "arena.h"

#define ALLOCATION_COUNT 100000
#define BLOCK_SIZE 32

static double seconds_between(clock_t start, clock_t end) {
    return (double)(end - start) / (double)CLOCKS_PER_SEC;
}

static void benchmark_arena(void) {
    Arena arena = {0};
    size_t capacity = ALLOCATION_COUNT * BLOCK_SIZE + 64;

    if (!arena_init(&arena, capacity)) {
        puts("Could not initialize arena for benchmark.");
        return;
    }

    clock_t start = clock();

    for (size_t i = 0; i < ALLOCATION_COUNT; i++) {
        void *memory = arena_alloc(&arena, BLOCK_SIZE, 8);
        if (memory == NULL) {
            puts("Arena ran out of memory during benchmark.");
            arena_destroy(&arena);
            return;
        }
    }

    arena_reset(&arena);
    clock_t end = clock();

    printf("Arena allocate + reset: %.6f seconds\n",
           seconds_between(start, end));

    arena_destroy(&arena);
}

static void benchmark_malloc(void) {
    void **blocks = malloc(ALLOCATION_COUNT * sizeof(*blocks));

    if (blocks == NULL) {
        puts("Could not allocate benchmark pointer array.");
        return;
    }

    clock_t start = clock();

    for (size_t i = 0; i < ALLOCATION_COUNT; i++) {
        blocks[i] = malloc(BLOCK_SIZE);
        if (blocks[i] == NULL) {
            puts("malloc failed during benchmark.");

            for (size_t j = 0; j < i; j++) {
                free(blocks[j]);
            }

            free(blocks);
            return;
        }
    }

    for (size_t i = 0; i < ALLOCATION_COUNT; i++) {
        free(blocks[i]);
    }

    clock_t end = clock();

    printf("malloc + free:          %.6f seconds\n",
           seconds_between(start, end));

    free(blocks);
}

int main(void) {
    printf("Allocation count: %d\n", ALLOCATION_COUNT);
    printf("Block size: %d bytes\n\n", BLOCK_SIZE);

    benchmark_arena();
    benchmark_malloc();

    return 0;
}