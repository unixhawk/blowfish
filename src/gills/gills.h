#ifndef BLOW_GILLS_H
#define BLOW_GILLS_H

#include <stdbool.h>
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
    GillsBlock *blocks;
    uint32_t    count;
    uint32_t    cap;
    size_t      used;
    size_t      peak;
    size_t      limit; /* 0 = unlimited */
} Gills;

void  gills_init(Gills *g);
void  gills_free_all(Gills *g);
void *gills_alloc(Gills *g, size_t size);
void  gills_set_limit(Gills *g, size_t limit);
void  gills_print_stats(Gills *g, const char *tag);

#endif /* BLOW_GILLS_H */
