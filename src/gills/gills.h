#ifndef BLOW_GILLS_H
#define BLOW_GILLS_H

#include <stdatomic.h>
#include <stdbool.h>
#ifndef BLOW_PROFILE_MCU
#include <pthread.h>
#endif
#include <stddef.h>
#include <stdint.h>

typedef struct {
    void  *ptr;
    size_t size;
    bool   marked;
} GillsBlock;

/*
 * Gills v0: the VM's tracked heap. Every allocation is recorded with its size
 * so the collector and profiles can reason about memory, not just pointer
 * identity. Regions, grants and per-thread heaps build on top of this.
 */
typedef struct {
    const char *name;
    uint32_t    name_len;
    uint8_t    *base;
    size_t      len;
    uint32_t    perms;
    uint32_t    gen;
    uint32_t    agg_name; /* class name id for aggregate slices */
    uint32_t    agg_size; /* element stride; 0 = numeric slice */
    bool        str_slice; /* elements are VM-owned char pointers */
    bool        alive;
    bool        reserved; /* VM-owned (e.g. native slice results) */
#ifndef BLOW_PROFILE_MCU
    pthread_mutex_t *shared_lock; /* non-NULL for a Shared-backed view */
#endif
} GillsGrant;

#ifdef BLOW_PROFILE_MCU
typedef size_t GillsBudget; /* single-threaded core profile */
#else
typedef atomic_size_t GillsBudget;
#endif

typedef struct {
    GillsBlock *blocks;
    uint32_t    count;
    uint32_t    cap;
    size_t      used;
    size_t      peak;
    size_t      limit; /* 0 = unlimited; applies to the whole group */

    /* Threads share one budget counter. The root VM owns the counter; child
     * heaps point at the same atomic and are charged against the same limit. */
    GillsBudget  own_used;
    GillsBudget *group_used;

    GillsGrant *grants;
    uint32_t    gcount;
    uint32_t    gcap;
    uint32_t    next_gen;
} Gills;

void  gills_init(Gills *g);
void  gills_free_all(Gills *g);
void *gills_alloc(Gills *g, size_t size);
void  gills_set_limit(Gills *g, size_t limit);
void  gills_print_stats(Gills *g, const char *tag);

uint32_t gills_grant(Gills *g, const char *name, uint32_t name_len,
                     void *base, size_t len, uint32_t perms);
int      gills_find_grant(Gills *g, const char *name, uint32_t name_len);
bool     gills_revoke(Gills *g, const char *name, uint32_t name_len);

#endif /* BLOW_GILLS_H */
