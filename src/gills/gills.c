#include "gills.h"

#include <stdio.h>
#include <stdlib.h>

static void *xrealloc(void *p, size_t n) {
    void *q = realloc(p, n);
    if (!q) {
        fputs("blow: out of memory\n", stderr);
        abort();
    }
    return q;
}

void gills_init(Gills *g) {
    g->blocks = NULL;
    g->count = 0;
    g->cap = 0;
    g->used = 0;
    g->peak = 0;
    g->limit = 0;
}

void gills_set_limit(Gills *g, size_t limit) { g->limit = limit; }

void *gills_alloc(Gills *g, size_t size) {
    if (size == 0) {
        size = 1;
    }
    if (g->limit && g->used + size > g->limit) {
        fprintf(stderr,
                "blow: gills limit exceeded (need %zu, used %zu, limit %zu)\n",
                size, g->used, g->limit);
        abort();
    }
    void *p = calloc(1, size);
    if (!p) {
        fputs("blow: out of memory\n", stderr);
        abort();
    }
    if (g->count == g->cap) {
        uint32_t cap = g->cap ? g->cap * 2 : 16;
        g->blocks = (GillsBlock *)xrealloc(g->blocks,
                                           cap * sizeof(GillsBlock));
        g->cap = cap;
    }
    GillsBlock *b = &g->blocks[g->count++];
    b->ptr = p;
    b->size = size;
    b->marked = false;
    g->used += size;
    if (g->used > g->peak) {
        g->peak = g->used;
    }
    return p;
}

void gills_free_all(Gills *g) {
    for (uint32_t i = 0; i < g->count; i++) {
        free(g->blocks[i].ptr);
    }
    free(g->blocks);
    gills_init(g);
}

void gills_print_stats(Gills *g, const char *tag) {
    fprintf(stderr, "[gills] %s used=%zu peak=%zu blocks=%u limit=%zu\n", tag,
            g->used, g->peak, g->count, g->limit);
}
