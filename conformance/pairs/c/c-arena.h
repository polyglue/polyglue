#ifndef CONFORMANCE_PAIRS_C_ARENA_H
#define CONFORMANCE_PAIRS_C_ARENA_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

/* The memory of the values that one call builds, which is released as a whole after the call. */
typedef union c_block {
    union c_block* next;
    uint64_t alignment[2];
} c_block;

typedef struct c_arena {
    c_block* first;
} c_arena;

/* A host without memory cannot give a meaningful answer, so the process ends. */
static inline void* c_arena_take(c_arena* arena, uint64_t count, size_t size) {
    c_block* block = (c_block*)calloc(1, sizeof(c_block) + (size_t)count * size);

    if (!block) {
        fputs("The C host has no memory left\n", stderr);
        abort();
    }

    block->next = arena->first;
    arena->first = block;
    return block + 1;
}

static inline void c_arena_clear(c_arena* arena) {
    while (arena->first) {
        c_block* const block = arena->first;
        arena->first = block->next;
        free(block);
    }
}

#endif
