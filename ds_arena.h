#ifndef DS_ARENA_H
#define DS_ARENA_H

#include <stddef.h>

#include "ds_common.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ds_arena ds_arena;

ds_arena *ds_arena_create(size_t initial_bytes);
void ds_arena_destroy(ds_arena *arena);
void ds_arena_reset(ds_arena *arena);
void *ds_arena_alloc(ds_arena *arena, size_t size, size_t alignment);
void *ds_arena_calloc(ds_arena *arena, size_t count, size_t size, size_t alignment);
void *ds_arena_realloc(ds_arena *arena, void *old_ptr, size_t old_size, size_t new_size, size_t alignment);
size_t ds_arena_bytes_committed(const ds_arena *arena);
size_t ds_arena_bytes_used(const ds_arena *arena);

#ifdef __cplusplus
}
#endif

#endif /* DS_ARENA_H */
