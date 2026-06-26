#ifndef DS_RHMAP_H
#define DS_RHMAP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ds_arena.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef size_t (*ds_hash_fn)(const void *key, void *user);
typedef int (*ds_eq_fn)(const void *lhs, const void *rhs, void *user);

typedef struct ds_rhmap {
    _Alignas(64) unsigned char _cacheline_align;
    ds_arena *arena;
    unsigned char *keys;
    unsigned char *values;
    uint8_t *dib;
    unsigned char *scratch;
    size_t key_size;
    size_t value_size;
    size_t capacity;
    size_t size;
    size_t mask;
    size_t max_load;
    ds_hash_fn hash;
    ds_eq_fn eq;
    void *user;
} ds_rhmap;

void ds_rhmap_init(ds_rhmap *map,
                   ds_arena *arena,
                   size_t key_size,
                   size_t value_size,
                   size_t initial_capacity,
                   ds_hash_fn hash,
                   ds_eq_fn eq,
                   void *user);

void ds_rhmap_clear(ds_rhmap *map);
bool ds_rhmap_reserve(ds_rhmap *map, size_t min_capacity);
bool ds_rhmap_set(ds_rhmap *map, const void *key, const void *value);
void *ds_rhmap_get(ds_rhmap *map, const void *key);
const void *ds_rhmap_cget(const ds_rhmap *map, const void *key);
bool ds_rhmap_erase(ds_rhmap *map, const void *key);

static inline size_t ds_rhmap_size(const ds_rhmap *map)
{
    return map->size;
}

static inline size_t ds_rhmap_capacity(const ds_rhmap *map)
{
    return map->capacity;
}

#ifdef __cplusplus
}
#endif

#endif /* DS_RHMAP_H */
