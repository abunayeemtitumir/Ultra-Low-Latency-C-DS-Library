#ifndef DS_VECTOR_H
#define DS_VECTOR_H

#include <stdbool.h>
#include <string.h>

#include "ds_arena.h"

#define DS_VECTOR_DECLARE(NAME, TYPE) \
    typedef struct NAME { \
        _Alignas(64) unsigned char _cacheline_align; \
        TYPE *data; \
        size_t size; \
        size_t capacity; \
        ds_arena *arena; \
    } NAME; \
    static inline void NAME##_init(NAME *vec, ds_arena *arena) { \
        vec->data = NULL; \
        vec->size = 0u; \
        vec->capacity = 0u; \
        vec->arena = arena; \
    } \
    static inline size_t NAME##_size(const NAME *vec) { \
        return vec->size; \
    } \
    static inline size_t NAME##_capacity(const NAME *vec) { \
        return vec->capacity; \
    } \
    static inline TYPE *NAME##_data(NAME *vec) { \
        return vec->data; \
    } \
    static inline const TYPE *NAME##_cdata(const NAME *vec) { \
        return vec->data; \
    } \
    static inline void NAME##_clear(NAME *vec) { \
        vec->size = 0u; \
    } \
    static inline size_t NAME##_next_capacity(size_t current, size_t required) { \
        size_t grown = current ? current + (current >> 1u) : 8u; \
        if (grown < required) { \
            grown = required; \
        } \
        if (grown < current) { \
            grown = required; \
        } \
        return grown; \
    } \
    static inline bool NAME##_reserve(NAME *vec, size_t min_capacity) { \
        if (min_capacity <= vec->capacity) { \
            return true; \
        } \
        const size_t new_capacity = NAME##_next_capacity(vec->capacity, min_capacity); \
        const size_t bytes = new_capacity * sizeof(TYPE); \
        TYPE *new_data = (TYPE *)ds_arena_alloc(vec->arena, bytes, _Alignof(TYPE)); \
        if (new_data == NULL) { \
            return false; \
        } \
        if (vec->data != NULL && vec->size != 0u) { \
            memcpy(new_data, vec->data, vec->size * sizeof(TYPE)); \
        } \
        vec->data = new_data; \
        vec->capacity = new_capacity; \
        return true; \
    } \
    static inline bool NAME##_push(NAME *vec, TYPE value) { \
        if (vec->size == vec->capacity) { \
            if (!NAME##_reserve(vec, vec->size + 1u)) { \
                return false; \
            } \
        } \
        vec->data[vec->size++] = value; \
        return true; \
    } \
    static inline TYPE *NAME##_push_uninit(NAME *vec) { \
        if (vec->size == vec->capacity) { \
            if (!NAME##_reserve(vec, vec->size + 1u)) { \
                return NULL; \
            } \
        } \
        return &vec->data[vec->size++]; \
    } \
    static inline bool NAME##_pop(NAME *vec, TYPE *out_value) { \
        if (vec->size == 0u) { \
            return false; \
        } \
        vec->size--; \
        if (out_value != NULL) { \
            *out_value = vec->data[vec->size]; \
        } \
        return true; \
    } \
    static inline TYPE *NAME##_at(NAME *vec, size_t index) { \
        return (index < vec->size) ? &vec->data[index] : NULL; \
    } \
    static inline const TYPE *NAME##_cat(const NAME *vec, size_t index) { \
        return (index < vec->size) ? &vec->data[index] : NULL; \
    } \
    static inline bool NAME##_insert(NAME *vec, size_t index, TYPE value) { \
        if (index > vec->size) { \
            return false; \
        } \
        if (vec->size == vec->capacity) { \
            if (!NAME##_reserve(vec, vec->size + 1u)) { \
                return false; \
            } \
        } \
        if (index < vec->size) { \
            memmove(&vec->data[index + 1u], &vec->data[index], (vec->size - index) * sizeof(TYPE)); \
        } \
        vec->data[index] = value; \
        vec->size++; \
        return true; \
    } \
    static inline void NAME##_erase(NAME *vec, size_t index) { \
        if (index >= vec->size) { \
            return; \
        } \
        if (index + 1u < vec->size) { \
            memmove(&vec->data[index], &vec->data[index + 1u], (vec->size - index - 1u) * sizeof(TYPE)); \
        } \
        vec->size--; \
    } \
    static inline TYPE *NAME##_begin(NAME *vec) { \
        return vec->data; \
    } \
    static inline TYPE *NAME##_end(NAME *vec) { \
        return vec->data + vec->size; \
    } \
    static inline const TYPE *NAME##_cbegin(const NAME *vec) { \
        return vec->data; \
    } \
    static inline const TYPE *NAME##_cend(const NAME *vec) { \
        return vec->data + vec->size; \
    }

#endif /* DS_VECTOR_H */
