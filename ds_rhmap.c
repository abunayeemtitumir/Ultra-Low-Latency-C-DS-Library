#include "ds_rhmap.h"

#include <string.h>

static inline uint8_t ds_rhmap_dib_empty(void)
{
    return 0u;
}

static inline uint8_t ds_rhmap_dib_from_distance(size_t distance)
{
    return (uint8_t)(distance + 1u);
}

static inline size_t ds_rhmap_distance_from_dib(uint8_t dib)
{
    return (size_t)(dib - 1u);
}

static inline unsigned char *ds_rhmap_key_at(const ds_rhmap *map, size_t index)
{
    return map->keys + (index * map->key_size);
}

static inline unsigned char *ds_rhmap_value_at(const ds_rhmap *map, size_t index)
{
    return map->values + (index * map->value_size);
}


static size_t ds_rhmap_min_capacity(size_t requested)
{
    size_t cap = ds_next_pow2_size(requested < 8u ? 8u : requested);
    if (cap < 8u) {
        cap = 8u;
    }
    return cap;
}

static size_t ds_rhmap_max_load(size_t capacity)
{
    return capacity - (capacity >> 3u); /* 87.5% load. */
}

static bool ds_rhmap_allocate_storage(ds_rhmap *map, size_t capacity)
{
    const size_t key_bytes = capacity * map->key_size;
    const size_t value_bytes = capacity * map->value_size;
    const size_t dib_bytes = capacity * sizeof(uint8_t);
    const size_t slot_bytes = map->key_size + map->value_size;

    if (slot_bytes > (SIZE_MAX / 2u)) {
        return false;
    }

    unsigned char *keys = (unsigned char *)ds_arena_calloc(map->arena, capacity, map->key_size, _Alignof(max_align_t));
    unsigned char *values = (unsigned char *)ds_arena_calloc(map->arena, capacity, map->value_size, _Alignof(max_align_t));
    uint8_t *dib = (uint8_t *)ds_arena_calloc(map->arena, capacity, sizeof(uint8_t), _Alignof(uint8_t));
    unsigned char *scratch = (unsigned char *)ds_arena_alloc(map->arena, slot_bytes * 2u, _Alignof(max_align_t));

    (void)key_bytes;
    (void)value_bytes;
    (void)dib_bytes;

    if (keys == NULL || values == NULL || dib == NULL || scratch == NULL) {
        return false;
    }

    map->keys = keys;
    map->values = values;
    map->dib = dib;
    map->scratch = scratch;
    map->capacity = capacity;
    map->mask = capacity - 1u;
    map->max_load = ds_rhmap_max_load(capacity);
    return true;
}

static bool ds_rhmap_resize(ds_rhmap *map, size_t new_capacity)
{
    ds_rhmap new_map = *map;
    new_map.keys = NULL;
    new_map.values = NULL;
    new_map.dib = NULL;
    new_map.scratch = NULL;
    new_map.capacity = 0u;
    new_map.mask = 0u;
    new_map.max_load = 0u;
    new_map.size = 0u;

    if (!ds_rhmap_allocate_storage(&new_map, new_capacity)) {
        return false;
    }

    for (size_t i = 0u; i < map->capacity; ++i) {
        if (map->dib[i] != ds_rhmap_dib_empty()) {
            const unsigned char *key = ds_rhmap_key_at(map, i);
            const unsigned char *value = ds_rhmap_value_at(map, i);

            size_t index = new_map.hash(key, new_map.user) & new_map.mask;
            uint8_t cur_dib = 1u;
            unsigned char *cur_buf = new_map.scratch;

            for (;;) {
                if (new_map.dib[index] == ds_rhmap_dib_empty()) {
                    memcpy(ds_rhmap_key_at(&new_map, index), key, map->key_size);
                    memcpy(ds_rhmap_value_at(&new_map, index), value, map->value_size);
                    new_map.dib[index] = cur_dib;
                    new_map.size++;
                    break;
                }

                const uint8_t resident_dib = new_map.dib[index];
                if (resident_dib < cur_dib) {
                    unsigned char *next_buf = (cur_buf == new_map.scratch) ? (new_map.scratch + (new_map.key_size + new_map.value_size)) : new_map.scratch;
                    memcpy(next_buf, ds_rhmap_key_at(&new_map, index), map->key_size);
                    memcpy(next_buf + map->key_size, ds_rhmap_value_at(&new_map, index), map->value_size);

                    memcpy(ds_rhmap_key_at(&new_map, index), key, map->key_size);
                    memcpy(ds_rhmap_value_at(&new_map, index), value, map->value_size);
                    new_map.dib[index] = cur_dib;

                    key = next_buf;
                    value = next_buf + map->key_size;
                    cur_buf = next_buf;
                    cur_dib = (uint8_t)(resident_dib + 1u);
                } else {
                    cur_dib++;
                }

                index = (index + 1u) & new_map.mask;
            }
        }
    }

    *map = new_map;
    return true;
}

void ds_rhmap_init(ds_rhmap *map,
                   ds_arena *arena,
                   size_t key_size,
                   size_t value_size,
                   size_t initial_capacity,
                   ds_hash_fn hash,
                   ds_eq_fn eq,
                   void *user)
{
    map->arena = arena;
    map->keys = NULL;
    map->values = NULL;
    map->dib = NULL;
    map->scratch = NULL;
    map->key_size = key_size;
    map->value_size = value_size;
    map->capacity = 0u;
    map->size = 0u;
    map->mask = 0u;
    map->max_load = 0u;
    map->hash = hash;
    map->eq = eq;
    map->user = user;

    const size_t cap = ds_rhmap_min_capacity(initial_capacity);
    (void)ds_rhmap_allocate_storage(map, cap);
}

void ds_rhmap_clear(ds_rhmap *map)
{
    if (map == NULL || map->dib == NULL) {
        return;
    }

    memset(map->dib, 0, map->capacity * sizeof(uint8_t));
    map->size = 0u;
}

bool ds_rhmap_reserve(ds_rhmap *map, size_t min_capacity)
{
    if (map == NULL) {
        return false;
    }

    if (map->capacity >= min_capacity) {
        return true;
    }

    return ds_rhmap_resize(map, ds_rhmap_min_capacity(min_capacity));
}

bool ds_rhmap_set(ds_rhmap *map, const void *key, const void *value)
{
    if (map == NULL || key == NULL || value == NULL) {
        return false;
    }

    if (map->size + 1u > map->max_load) {
        const size_t new_capacity = (map->capacity == 0u) ? 8u : (map->capacity << 1u);
        if (!ds_rhmap_resize(map, new_capacity)) {
            return false;
        }
    }

    size_t index = map->hash(key, map->user) & map->mask;
    uint8_t cur_dib = 1u;

    unsigned char *incoming_key = (unsigned char *)key;
    unsigned char *incoming_value = (unsigned char *)value;
    unsigned char *cur_buf = map->scratch;

    for (;;) {
        if (map->dib[index] == ds_rhmap_dib_empty()) {
            memcpy(ds_rhmap_key_at(map, index), incoming_key, map->key_size);
            memcpy(ds_rhmap_value_at(map, index), incoming_value, map->value_size);
            map->dib[index] = cur_dib;
            map->size++;
            return true;
        }

        if (map->eq(ds_rhmap_key_at(map, index), incoming_key, map->user) != 0) {
            memcpy(ds_rhmap_value_at(map, index), incoming_value, map->value_size);
            return true;
        }

        const uint8_t resident_dib = map->dib[index];
        if (resident_dib < cur_dib) {
            unsigned char *next_buf = (cur_buf == map->scratch) ? (map->scratch + (map->key_size + map->value_size)) : map->scratch;
            memcpy(next_buf, ds_rhmap_key_at(map, index), map->key_size);
            memcpy(next_buf + map->key_size, ds_rhmap_value_at(map, index), map->value_size);

            memcpy(ds_rhmap_key_at(map, index), incoming_key, map->key_size);
            memcpy(ds_rhmap_value_at(map, index), incoming_value, map->value_size);
            map->dib[index] = cur_dib;

            incoming_key = next_buf;
            incoming_value = next_buf + map->key_size;
            cur_buf = next_buf;
            cur_dib = (uint8_t)(resident_dib + 1u);
        } else {
            cur_dib++;
        }

        index = (index + 1u) & map->mask;
    }
}

void *ds_rhmap_get(ds_rhmap *map, const void *key)
{
    return (void *)ds_rhmap_cget(map, key);
}

const void *ds_rhmap_cget(const ds_rhmap *map, const void *key)
{
    if (map == NULL || key == NULL || map->dib == NULL) {
        return NULL;
    }

    size_t index = map->hash(key, map->user) & map->mask;
    uint8_t cur_dib = 1u;

    for (;;) {
        const uint8_t resident_dib = map->dib[index];
        if (resident_dib == ds_rhmap_dib_empty()) {
            return NULL;
        }

        if (resident_dib < cur_dib) {
            return NULL;
        }

        if (map->eq(ds_rhmap_key_at(map, index), key, map->user) != 0) {
            return ds_rhmap_value_at(map, index);
        }

        index = (index + 1u) & map->mask;
        cur_dib++;
    }
}

bool ds_rhmap_erase(ds_rhmap *map, const void *key)
{
    if (map == NULL || key == NULL || map->dib == NULL) {
        return false;
    }

    size_t index = map->hash(key, map->user) & map->mask;
    uint8_t cur_dib = 1u;

    for (;;) {
        const uint8_t resident_dib = map->dib[index];
        if (resident_dib == ds_rhmap_dib_empty()) {
            return false;
        }

        if (resident_dib < cur_dib) {
            return false;
        }

        if (map->eq(ds_rhmap_key_at(map, index), key, map->user) != 0) {
            break;
        }

        index = (index + 1u) & map->mask;
        cur_dib++;
    }

    size_t hole = index;
    for (;;) {
        size_t next = (hole + 1u) & map->mask;
        uint8_t next_dib = map->dib[next];

        if (next_dib == ds_rhmap_dib_empty() || next_dib == 1u) {
            map->dib[hole] = ds_rhmap_dib_empty();
            map->size--;
            return true;
        }

        memcpy(ds_rhmap_key_at(map, hole), ds_rhmap_key_at(map, next), map->key_size);
        memcpy(ds_rhmap_value_at(map, hole), ds_rhmap_value_at(map, next), map->value_size);
        map->dib[hole] = (uint8_t)(next_dib - 1u);

        hole = next;
    }
}
