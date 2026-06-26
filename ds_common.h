#ifndef DS_COMMON_H
#define DS_COMMON_H

#include <stddef.h>
#include <stdint.h>

#if !defined(__STDC_VERSION__) || (__STDC_VERSION__ < 201112L)
# error "This library requires at least C11."
#endif

#define DS_CACHELINE_SIZE 64u

_Static_assert((DS_CACHELINE_SIZE & (DS_CACHELINE_SIZE - 1u)) == 0u, "cacheline must be power of two");
_Static_assert(DS_CACHELINE_SIZE >= 64u, "cacheline must be at least 64 bytes");

#if defined(__GNUC__) || defined(__clang__)
# define DS_LIKELY(x)   __builtin_expect(!!(x), 1)
# define DS_UNLIKELY(x) __builtin_expect(!!(x), 0)
#else
# define DS_LIKELY(x)   (x)
# define DS_UNLIKELY(x) (x)
#endif

#define DS_CONTAINER_OF(ptr, type, member) \
    ((type *)((unsigned char *)(ptr) - offsetof(type, member)))

static inline size_t ds_align_up_size(size_t value, size_t alignment)
{
    return (value + (alignment - 1u)) & ~(alignment - 1u);
}

static inline uintptr_t ds_align_up_ptr(uintptr_t value, size_t alignment)
{
    return (value + (uintptr_t)(alignment - 1u)) & ~(uintptr_t)(alignment - 1u);
}

static inline size_t ds_next_pow2_size(size_t v)
{
    if (v <= 1u) {
        return 1u;
    }

    v--;
    v |= v >> 1u;
    v |= v >> 2u;
    v |= v >> 4u;
    v |= v >> 8u;
    v |= v >> 16u;
#if SIZE_MAX > UINT32_MAX
    v |= v >> 32u;
#endif
    v++;

    return v;
}

static inline int ds_is_pow2_size(size_t v)
{
    return v != 0u && ((v & (v - 1u)) == 0u);
}

#endif /* DS_COMMON_H */
