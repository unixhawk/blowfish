#include <stdlib.h>

#include "lower_internal.h"

static void *xrealloc(void *p, size_t n) {
    void *q = realloc(p, n);
    if (!q) {
        abort();
    }
    return q;
}

bool loop_inside(L *l) { return l->loop_count > 0; }

void loop_push(L *l) {
    if (l->loop_count == l->loop_cap) {
        size_t cap = l->loop_cap ? l->loop_cap * 2 : 4;
        l->loops = (LoopCtx *)xrealloc(l->loops, cap * sizeof(LoopCtx));
        l->loop_cap = cap;
    }
    LoopCtx *c = &l->loops[l->loop_count++];
    c->continue_to = 0;
    c->try_base = l->try_depth;
    c->has_continue = false;
    c->breaks = NULL;
    c->bcount = c->bcap = 0;
    c->conts = NULL;
    c->ccount = c->ccap = 0;
}

static void patch_all(L *l, uint32_t *at, size_t n) {
    for (size_t i = 0; i < n; i++) {
        patch_u32(l, at[i], l->chunk->count);
    }
}

void loop_set_continue(L *l, uint32_t off) {
    if (!loop_inside(l)) {
        return;
    }
    LoopCtx *c = &l->loops[l->loop_count - 1];
    for (size_t i = 0; i < c->ccount; i++) {
        patch_u32(l, c->conts[i], off);
    }
    c->ccount = 0;
    c->continue_to = off;
    c->has_continue = true;
}

void loop_continue(L *l, BlowfishSpan span) {
    if (!loop_inside(l)) {
        diag_l(l, "E0220", span, "`continue` outside a loop");
        return;
    }
    LoopCtx *c = &l->loops[l->loop_count - 1];
    try_pop_to(l, c->try_base);
    emit_op(l, OP_JUMP);
    if (c->has_continue) {
        emit_u32(l, c->continue_to);
        return;
    }
    if (c->ccount == c->ccap) {
        size_t cap = c->ccap ? c->ccap * 2 : 4;
        c->conts = (uint32_t *)xrealloc(c->conts, cap * sizeof(uint32_t));
        c->ccap = cap;
    }
    c->conts[c->ccount++] = l->chunk->count;
    emit_u32(l, 0);
}

void loop_break(L *l, BlowfishSpan span) {
    if (!loop_inside(l)) {
        diag_l(l, "E0220", span, "`break` outside a loop");
        return;
    }
    LoopCtx *c = &l->loops[l->loop_count - 1];
    try_pop_to(l, c->try_base);
    if (c->bcount == c->bcap) {
        size_t cap = c->bcap ? c->bcap * 2 : 4;
        c->breaks = (uint32_t *)xrealloc(c->breaks, cap * sizeof(uint32_t));
        c->bcap = cap;
    }
    emit_op(l, OP_JUMP);
    c->breaks[c->bcount++] = l->chunk->count;
    emit_u32(l, 0);
}

void loop_finish(L *l) {
    if (!loop_inside(l)) {
        return;
    }
    LoopCtx *c = &l->loops[l->loop_count - 1];
    patch_all(l, c->breaks, c->bcount);
    patch_all(l, c->conts, c->ccount);
    free(c->breaks);
    free(c->conts);
    l->loop_count--;
}
