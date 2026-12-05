#include <stdint.h>
#include <stdio.h>

#include "arena.h"
#include "priority_pool.h"

static void demo_arena(void) {
    puts("=== Arena Allocator ===");

    Arena arena = {0};

    if (!arena_init(&arena, 1024)) {
        puts("Arena initialization failed.");
        return;
    }

    int *number = arena_alloc(&arena, sizeof(*number), _Alignof(int));
    double *value = arena_alloc(&arena, sizeof(*value), _Alignof(double));

    if (number == NULL || value == NULL) {
        puts("Arena allocation failed.");
        arena_destroy(&arena);
        return;
    }

    *number = 42;
    *value = 3.14;

    printf("number = %d\n", *number);
    printf("value = %.2f\n", *value);
    printf("int alignment: %s\n",
           (uintptr_t)number % _Alignof(int) == 0 ? "OK" : "FAILED");
    printf("double alignment: %s\n",
           (uintptr_t)value % _Alignof(double) == 0 ? "OK" : "FAILED");

    ArenaMark mark = arena_mark(&arena);

    int *temporary = arena_alloc(
        &arena, sizeof(*temporary), _Alignof(int)
    );

    if (temporary != NULL) {
        *temporary = 999;
        printf("temporary = %d\n", *temporary);
    }

    printf("Used before rewind: %zu bytes\n", arena_used(&arena));

    if (arena_rewind(&arena, mark)) {
        printf("Used after rewind: %zu bytes\n", arena_used(&arena));
    } else {
        puts("Rewind failed.");
    }

    arena_reset(&arena);
    printf("Used after reset: %zu bytes\n", arena_used(&arena));

    arena_destroy(&arena);
}

static void demo_priority_pool(void) {
    puts("\n=== Priority-Based Memory Pool ===");

    PriorityPool pool = {0};

    /*
       Each block is large enough for a small object.
       The pool has 2 low, 2 medium, and 2 high reserved blocks.
    */
    if (!priority_pool_init(&pool, 64, 2, 2, 2)) {
        puts("Priority pool initialization failed.");
        return;
    }

    int *low = priority_pool_alloc(&pool, 2);
    int *medium = priority_pool_alloc(&pool, 5);
    int *high = priority_pool_alloc(&pool, 10);

    if (low != NULL) {
        *low = 20;
        printf("Low priority allocation: %d\n", *low);
    }

    if (medium != NULL) {
        *medium = 50;
        printf("Medium priority allocation: %d\n", *medium);
    }

    if (high != NULL) {
        *high = 100;
        printf("High priority allocation: %d\n", *high);
    }

    printf("Blocks available to priority 2: %zu\n",
           priority_pool_available(&pool, 2));
    printf("Blocks available to priority 5: %zu\n",
           priority_pool_available(&pool, 5));
    printf("Blocks available to priority 10: %zu\n",
           priority_pool_available(&pool, 10));

    if (low != NULL) {
        priority_pool_free(&pool, low);
    }
    if (medium != NULL) {
        priority_pool_free(&pool, medium);
    }
    if (high != NULL) {
        priority_pool_free(&pool, high);
    }

    priority_pool_destroy(&pool);
}

int main(void) {
    demo_arena();
    demo_priority_pool();
    return 0;
}