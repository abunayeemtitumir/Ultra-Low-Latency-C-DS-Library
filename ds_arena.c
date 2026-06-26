#include "ds_arena.h"

#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

typedef struct ds_arena_block {
    struct ds_arena_block *next;
    size_t capacity;
    size_t used;
    unsigned char data[];
} ds_arena_block;

struct ds_arena {
    _Alignas(64) unsigned char _cacheline_align;
    atomic_flag lock;
    ds_arena_block *blocks;
    ds_arena_block *current;
    size_t default_block_bytes;
    size_t bytes_committed;
};

static inline void ds_arena_lock(atomic_flag *lock)
{
    while (atomic_flag_test_and_set_explicit(lock, memory_order_acquire)) {
        /* Busy-wait: the critical section is tiny and avoids kernel transitions. */
    }
}

static inline void ds_arena_unlock(atomic_flag *lock)
{
    atomic_flag_clear_explicit(lock, memory_order_release);
}

static ds_arena_block *ds_arena_block_create(size_t capacity)
{
    const size_t total = sizeof(ds_arena_block) + capacity + DS_CACHELINE_SIZE;
    ds_arena_block *block = (ds_arena_block *)malloc(total);
    if (block == NULL) {
        return NULL;
    }

    block->next = NULL;
    block->capacity = capacity + DS_CACHELINE_SIZE;
    block->used = 0u;
    return block;
}

static void *ds_arena_alloc_locked(ds_arena *arena, size_t size, size_t alignment)
{
    if (alignment < sizeof(void *)) {
        alignment = sizeof(void *);
    }

    if (!ds_is_pow2_size(alignment)) {
        alignment = ds_next_pow2_size(alignment);
    }

    if (arena->current == NULL) {
        size_t new_capacity = arena->default_block_bytes;
        if (new_capacity < size + alignment) {
            new_capacity = size + alignment;
        }
        ds_arena_block *block = ds_arena_block_create(new_capacity);
        if (block == NULL) {
            return NULL;
        }
        arena->blocks = block;
        arena->current = block;
        arena->bytes_committed += block->capacity;
    }

    ds_arena_block *block = arena->current;
    uintptr_t base = (uintptr_t)block->data;
    uintptr_t cursor = base + block->used;
    uintptr_t aligned = ds_align_up_ptr(cursor, alignment);
    size_t padding = (size_t)(aligned - cursor);

    if (padding + size <= block->capacity - block->used) {
        block->used += padding + size;
        return (void *)aligned;
    }

    size_t new_capacity = arena->default_block_bytes;
    if (new_capacity < size + alignment) {
        new_capacity = size + alignment;
    }
    ds_arena_block *new_block = ds_arena_block_create(new_capacity);
    if (new_block == NULL) {
        return NULL;
    }

    block->next = new_block;
    arena->current = new_block;
    arena->bytes_committed += new_block->capacity;

    base = (uintptr_t)new_block->data;
    cursor = base;
    aligned = ds_align_up_ptr(cursor, alignment);
    padding = (size_t)(aligned - cursor);
    new_block->used = padding + size;

    return (void *)aligned;
}

ds_arena *ds_arena_create(size_t initial_bytes)
{
    ds_arena *arena = (ds_arena *)malloc(sizeof(*arena));
    if (arena == NULL) {
        return NULL;
    }

    arena->lock = (atomic_flag)ATOMIC_FLAG_INIT;
    arena->blocks = NULL;
    arena->current = NULL;
    arena->default_block_bytes = (initial_bytes == 0u) ? (64u * 1024u) : initial_bytes;
    arena->bytes_committed = 0u;

    ds_arena_lock(&arena->lock);
    ds_arena_block *block = ds_arena_block_create(arena->default_block_bytes);
    if (block == NULL) {
        ds_arena_unlock(&arena->lock);
        free(arena);
        return NULL;
    }
    arena->blocks = block;
    arena->current = block;
    arena->bytes_committed += block->capacity;
    ds_arena_unlock(&arena->lock);

    return arena;
}

void ds_arena_destroy(ds_arena *arena)
{
    if (arena == NULL) {
        return;
    }

    ds_arena_lock(&arena->lock);
    ds_arena_block *block = arena->blocks;
    while (block != NULL) {
        ds_arena_block *next = block->next;
        free(block);
        block = next;
    }
    arena->blocks = NULL;
    arena->current = NULL;
    arena->bytes_committed = 0u;
    ds_arena_unlock(&arena->lock);

    free(arena);
}

void ds_arena_reset(ds_arena *arena)
{
    if (arena == NULL) {
        return;
    }

    ds_arena_lock(&arena->lock);
    for (ds_arena_block *block = arena->blocks; block != NULL; block = block->next) {
        block->used = 0u;
    }
    arena->current = arena->blocks;
    ds_arena_unlock(&arena->lock);
}

void *ds_arena_alloc(ds_arena *arena, size_t size, size_t alignment)
{
    if (arena == NULL || size == 0u) {
        return NULL;
    }

    ds_arena_lock(&arena->lock);
    void *result = ds_arena_alloc_locked(arena, size, alignment);
    ds_arena_unlock(&arena->lock);
    return result;
}

void *ds_arena_calloc(ds_arena *arena, size_t count, size_t size, size_t alignment)
{
    if (count == 0u || size == 0u) {
        return NULL;
    }

    if (count > (SIZE_MAX / size)) {
        return NULL;
    }

    const size_t total = count * size;
    void *ptr = ds_arena_alloc(arena, total, alignment);
    if (ptr != NULL) {
        memset(ptr, 0, total);
    }
    return ptr;
}

void *ds_arena_realloc(ds_arena *arena, void *old_ptr, size_t old_size, size_t new_size, size_t alignment)
{
    if (old_ptr == NULL) {
        return ds_arena_alloc(arena, new_size, alignment);
    }

    if (new_size == 0u) {
        return NULL;
    }

    void *new_ptr = ds_arena_alloc(arena, new_size, alignment);
    if (new_ptr == NULL) {
        return NULL;
    }

    const size_t copy_size = (old_size < new_size) ? old_size : new_size;
    memcpy(new_ptr, old_ptr, copy_size);
    return new_ptr;
}

size_t ds_arena_bytes_committed(const ds_arena *arena)
{
    return (arena == NULL) ? 0u : arena->bytes_committed;
}

size_t ds_arena_bytes_used(const ds_arena *arena)
{
    if (arena == NULL) {
        return 0u;
    }

    size_t used = 0u;
    for (const ds_arena_block *block = arena->blocks; block != NULL; block = block->next) {
        used += block->used;
    }
    return used;
}
