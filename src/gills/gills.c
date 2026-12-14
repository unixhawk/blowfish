#include "gills.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void *xrealloc(void *p, size_t n) {
    void *q = realloc(p, n);
    if (!q) {
#ifndef BLOW_PROFILE_MCU
        fputs("blow: out of memory\n", stderr);
#endif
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
#ifdef BLOW_PROFILE_MCU
    g->own_used = 0;
#else
    atomic_init(&g->own_used, 0);
#endif
    g->group_used = &g->own_used;
    g->grants = NULL;
    g->gcount = 0;
    g->gcap = 0;
    g->next_gen = 1;
}

uint32_t gills_grant(Gills *g, const char *name, uint32_t name_len,
                     void *base, size_t len, uint32_t perms) {
    if (g->gcount == g->gcap) {
        uint32_t cap = g->gcap ? g->gcap * 2 : 4;
        g->grants =
            (GillsGrant *)xrealloc(g->grants, cap * sizeof(GillsGrant));
        g->gcap = cap;
    }
    GillsGrant *gr = &g->grants[g->gcount];
    gr->name = name;
    gr->name_len = name_len;
    gr->base = (uint8_t *)base;
    gr->len = len;
    gr->perms = perms;
    gr->gen = g->next_gen++;
    gr->agg_name = UINT32_MAX;
    gr->agg_size = 0;
    gr->str_slice = false;
    gr->alive = true;
    gr->reserved = false;
#ifndef BLOW_PROFILE_MCU
    gr->shared_lock = NULL;
#endif
    return g->gcount++;
}

int gills_find_grant(Gills *g, const char *name, uint32_t name_len) {
    for (uint32_t i = 0; i < g->gcount; i++) {
        GillsGrant *gr = &g->grants[i];
        if (gr->alive && !gr->reserved && gr->name_len == name_len &&
            memcmp(gr->name, name, name_len) == 0) {
            return (int)i;
        }
    }
    return -1;
}

bool gills_revoke(Gills *g, const char *name, uint32_t name_len) {
    int id = gills_find_grant(g, name, name_len);
    if (id < 0) {
        return false;
    }
    g->grants[id].alive = false;
    g->grants[id].gen = g->next_gen++;
    return true;
}

void gills_set_limit(Gills *g, size_t limit) { g->limit = limit; }

/* Charges one allocation to the shared group budget. Threads race on the
 * same counter, so the check and the add form one compare-exchange loop. */
static void reserve_group(Gills *g, size_t size) {
#ifdef BLOW_PROFILE_MCU
    size_t cur = *g->group_used;
    if (g->limit && (cur > g->limit || size > g->limit - cur)) {
        abort();
    }
    *g->group_used = cur + size;
    return;
#else
    size_t cur = atomic_load_explicit(g->group_used, memory_order_relaxed);
    for (;;) {
        bool over = g->limit && (cur > g->limit || size > g->limit - cur);
        if (over) {
#ifndef BLOW_PROFILE_MCU
            fprintf(stderr,
                    "blow: gills limit exceeded (need %zu, used %zu, "
                    "limit %zu); aborting because limit errors are not "
                    "propagated\n", size, cur, g->limit);
#endif
            abort();
        }
        if (atomic_compare_exchange_weak_explicit(
                g->group_used, &cur, cur + size, memory_order_relaxed,
                memory_order_relaxed)) {
            return;
        }
    }
#endif
}

/* Limit violations abort: callers have no BLOW_ERR_LIMIT recovery path yet. */
void *gills_alloc(Gills *g, size_t size) {
    if (size == 0) {
        size = 1;
    }
    reserve_group(g, size);
    void *p = calloc(1, size);
    if (!p) {
#ifndef BLOW_PROFILE_MCU
        fputs("blow: out of memory\n", stderr);
#endif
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
#ifdef BLOW_PROFILE_MCU
        *g->group_used -= g->blocks[i].size;
#else
        atomic_fetch_sub_explicit(g->group_used, g->blocks[i].size,
                                  memory_order_relaxed);
#endif
        free(g->blocks[i].ptr);
    }
    free(g->blocks);
    free(g->grants);
    gills_init(g);
}

void gills_print_stats(Gills *g, const char *tag) {
#ifndef BLOW_PROFILE_MCU
    fprintf(stderr, "[gills] %s used=%zu peak=%zu blocks=%u limit=%zu\n", tag,
            g->used, g->peak, g->count, g->limit);
#else
    (void)g;
    (void)tag;
#endif
}
