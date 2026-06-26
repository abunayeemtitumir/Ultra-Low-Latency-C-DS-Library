#define _POSIX_C_SOURCE 200809L

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(__x86_64__) || defined(_M_X64) || defined(__i386) || defined(_M_IX86)
# include <x86intrin.h>
# define DS_HAVE_RDTSC 1
#else
# define DS_HAVE_RDTSC 0
#endif

#include "ds_vector.h"
#include "ds_list.h"
#include "ds_rhmap.h"

DS_VECTOR_DECLARE(u64_vec, uint64_t)

typedef struct bench_node {
    uint64_t value;
    ds_list_head link;
} bench_node;

static size_t bench_hash_u64(const void *key, void *user)
{
    (void)user;
    const uint64_t x = *(const uint64_t *)key;
    uint64_t z = x + UINT64_C(0x9E3779B97F4A7C15);
    z = (z ^ (z >> 30u)) * UINT64_C(0xBF58476D1CE4E5B9);
    z = (z ^ (z >> 27u)) * UINT64_C(0x94D049BB133111EB);
    z ^= z >> 31u;
    return (size_t)z;
}

static int bench_eq_u64(const void *lhs, const void *rhs, void *user)
{
    (void)user;
    return (*(const uint64_t *)lhs == *(const uint64_t *)rhs);
}

static double ts_diff_ns(const struct timespec *a, const struct timespec *b)
{
    const double sec = (double)(b->tv_sec - a->tv_sec);
    const double nsec = (double)(b->tv_nsec - a->tv_nsec);
    return sec * 1e9 + nsec;
}

static uint64_t rdtsc_now(void)
{
#if DS_HAVE_RDTSC
    return __rdtsc();
#else
    return 0u;
#endif
}

int main(void)
{
    enum { N = 1000000 };

    ds_arena *arena = ds_arena_create(16u * 1024u * 1024u);
    if (arena == NULL) {
        fputs("arena create failed\n", stderr);
        return EXIT_FAILURE;
    }

    u64_vec vec;
    u64_vec_init(&vec, arena);

    struct timespec t0, t1;
    uint64_t c0, c1;

    c0 = rdtsc_now();
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (uint64_t i = 0u; i < (uint64_t)N; ++i) {
        if (!u64_vec_push(&vec, i)) {
            fputs("vector push failed\n", stderr);
            ds_arena_destroy(arena);
            return EXIT_FAILURE;
        }
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    c1 = rdtsc_now();
    uint64_t checksum = 0u;
    for (size_t i = 0u; i < u64_vec_size(&vec); ++i) {
        checksum += vec.data[i];
    }
    const double vec_ns = ts_diff_ns(&t0, &t1);
    const double vec_ops = (double)N;
    printf("vector:  %.3f ms, %.2f ops/s, %.2f ns/op, cycles=%" PRIu64 ", checksum=%" PRIu64 "\n",
           vec_ns / 1e6, (vec_ops * 1e9) / vec_ns, vec_ns / vec_ops, (c1 - c0), checksum);

    ds_list_head head;
    ds_list_init(&head);

    enum { L = 200000 };
    bench_node *nodes = (bench_node *)ds_arena_alloc(arena, sizeof(bench_node) * (size_t)L, _Alignof(bench_node));
    if (nodes == NULL) {
        fputs("list alloc failed\n", stderr);
        ds_arena_destroy(arena);
        return EXIT_FAILURE;
    }

    c0 = rdtsc_now();
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (size_t i = 0u; i < (size_t)L; ++i) {
        nodes[i].value = (uint64_t)i;
        ds_list_init(&nodes[i].link);
        ds_list_push_back(&head, &nodes[i].link);
    }
    size_t list_count = 0u;
    uint64_t list_sum = 0u;
    ds_list_head *pos;
    for (pos = head.next; pos != &head; pos = pos->next) {
        bench_node *node = ds_list_entry(pos, bench_node, link);
        list_sum += node->value;
        ++list_count;
    }
    for (size_t i = 0u; i < (size_t)L; ++i) {
        ds_list_remove(&nodes[i].link);
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    c1 = rdtsc_now();
    const double list_ns = ts_diff_ns(&t0, &t1);
    printf("list:    %.3f ms, %.2f ops/s, cycles=%" PRIu64 ", count=%zu, sum=%" PRIu64 "\n",
           list_ns / 1e6, ((double)L * 2.0) * 1e9 / list_ns, (c1 - c0), list_count, list_sum);

    ds_rhmap map;
    ds_rhmap_init(&map, arena, sizeof(uint64_t), sizeof(uint64_t), 1024u, bench_hash_u64, bench_eq_u64, NULL);

    enum { M = 500000 };
    c0 = rdtsc_now();
    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (uint64_t i = 0u; i < (uint64_t)M; ++i) {
        uint64_t key = i * 3u + 1u;
        uint64_t value = i ^ UINT64_C(0xDEADBEEFCAFEBABE);
        if (!ds_rhmap_set(&map, &key, &value)) {
            fputs("map set failed\n", stderr);
            ds_arena_destroy(arena);
            return EXIT_FAILURE;
        }
    }
    uint64_t map_sum = 0u;
    for (uint64_t i = 0u; i < (uint64_t)M; ++i) {
        uint64_t key = i * 3u + 1u;
        const uint64_t *value = (const uint64_t *)ds_rhmap_cget(&map, &key);
        if (value == NULL) {
            fputs("map lookup failed\n", stderr);
            ds_arena_destroy(arena);
            return EXIT_FAILURE;
        }
        map_sum += *value;
    }
    for (uint64_t i = 0u; i < (uint64_t)M; i += 2u) {
        uint64_t key = i * 3u + 1u;
        (void)ds_rhmap_erase(&map, &key);
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    c1 = rdtsc_now();
    const double map_ns = ts_diff_ns(&t0, &t1);
    printf("map:     %.3f ms, %.2f ops/s, cycles=%" PRIu64 ", size=%zu, sum=%" PRIu64 "\n",
           map_ns / 1e6, ((double)M * 2.5) * 1e9 / map_ns, (c1 - c0), ds_rhmap_size(&map), map_sum);

    printf("arena: committed=%zu used=%zu\n", ds_arena_bytes_committed(arena), ds_arena_bytes_used(arena));

    ds_arena_destroy(arena);
    return EXIT_SUCCESS;
}
