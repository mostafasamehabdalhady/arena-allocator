#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include "arena.h"
#include "priority_pool.h"

static void test_arena_allocation(void) {
    Arena arena = {0};
    assert(arena_init(&arena, 128));

    int *number = arena_alloc(&arena, sizeof(*number), _Alignof(int));
    double *value = arena_alloc(&arena, sizeof(*value), _Alignof(double));

    assert(number != NULL);
    assert(value != NULL);
    assert((uintptr_t)number % _Alignof(int) == 0);
    assert((uintptr_t)value % _Alignof(double) == 0);

    *number = 42;
    *value = 3.14;

    assert(*number == 42);
    assert(*value > 3.13 && *value < 3.15);

    arena_destroy(&arena);
}

static void test_arena_invalid_requests(void) {
    Arena arena = {0};
    assert(arena_init(&arena, 128));

    assert(arena_alloc(&arena, 0, 1) == NULL);
    assert(arena_alloc(&arena, 8, 0) == NULL);
    assert(arena_alloc(&arena, 8, 3) == NULL);
    assert(arena_alloc(&arena, 1024, _Alignof(int)) == NULL);

    arena_destroy(&arena);
}

static void test_arena_mark_rewind(void) {
    Arena arena = {0};
    assert(arena_init(&arena, 128));

    assert(arena_alloc(&arena, 16, 1) != NULL);
    size_t used_at_mark = arena_used(&arena);

    ArenaMark mark = arena_mark(&arena);

    assert(arena_alloc(&arena, 32, 1) != NULL);
    assert(arena_used(&arena) > used_at_mark);

    assert(arena_rewind(&arena, mark));
    assert(arena_used(&arena) == used_at_mark);

    arena_destroy(&arena);
}

static void test_arena_reset(void) {
    Arena arena = {0};
    assert(arena_init(&arena, 64));

    assert(arena_alloc(&arena, 32, 1) != NULL);
    arena_reset(&arena);

    assert(arena_used(&arena) == 0);
    assert(arena_remaining(&arena) == 64);

    arena_destroy(&arena);
}

static void test_priority_reserves(void) {
    PriorityPool pool = {0};

    assert(priority_pool_init(&pool, 32, 1, 1, 1));

    void *low_one = priority_pool_alloc(&pool, 1);
    assert(low_one != NULL);

    /*
       Low priority cannot consume the reserved medium and high blocks.
    */
    assert(priority_pool_alloc(&pool, 1) == NULL);

    void *medium_one = priority_pool_alloc(&pool, 5);
    assert(medium_one != NULL);

    /*
       Medium can use its own block and the low block, but not the high block.
    */
    void *medium_two = priority_pool_alloc(&pool, 5);
    assert(medium_two != NULL);
    assert(priority_pool_alloc(&pool, 5) == NULL);

    /*
       High priority can use the remaining high-priority block.
    */
    void *high_one = priority_pool_alloc(&pool, 10);
    assert(high_one != NULL);

    assert(priority_pool_free(&pool, low_one));
    assert(priority_pool_free(&pool, medium_one));
    assert(priority_pool_free(&pool, medium_two));
    assert(priority_pool_free(&pool, high_one));

    priority_pool_destroy(&pool);
}

static void test_priority_validation(void) {
    PriorityPool pool = {0};

    assert(priority_pool_init(&pool, 32, 1, 1, 1));
    assert(priority_pool_alloc(&pool, 0) == NULL);
    assert(priority_pool_alloc(&pool, 11) == NULL);

    priority_pool_destroy(&pool);
}

int main(void) {
    test_arena_allocation();
    test_arena_invalid_requests();
    test_arena_mark_rewind();
    test_arena_reset();
    test_priority_reserves();
    test_priority_validation();

    puts("All tests passed.");
    return 0;
}