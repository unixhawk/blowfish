#include <stdlib.h>
#include <string.h>

#include "opt_internal.h"

typedef struct {
    uint32_t *loc;
    uint32_t *glob;
    uint32_t  lcount;
    uint32_t  gcount;
} Known;

static void reset_locals(Known *k) {
    for (uint32_t i = 0; i < k->lcount; i++) {
        k->loc[i] = UINT32_MAX;
    }
}

static void reset_globals(Known *k) {
    for (uint32_t i = 0; i < k->gcount; i++) {
        k->glob[i] = UINT32_MAX;
    }
}

static void reset_all(Known *k) {
    reset_locals(k);
    reset_globals(k);
}

static uint32_t const_before(Chunk *c, OptScan *s, uint32_t i) {
    if (i == 0) {
        return UINT32_MAX;
    }
    OptIns *prev = &s->ins[i - 1];
    if (prev->op != OP_CONST || s->target[s->ins[i].off]) {
        return UINT32_MAX;
    }
    uint32_t k = opt_rd32(c->code + prev->off + 1);
    return k < c->ccount ? k : UINT32_MAX;
}

bool opt_propagate_chunk(Program *p, Chunk *c, uint32_t *propagated) {
    OptScan s;
    if (!opt_scan_chunk(c, &s)) {
        return false;
    }

    Known k;
    k.lcount = (uint32_t)(c->local_count > 0 ? c->local_count : 0);
    k.gcount = p->global_count;
    k.loc = (uint32_t *)malloc((size_t)(k.lcount ? k.lcount : 1) *
                               sizeof(uint32_t));
    k.glob = (uint32_t *)malloc((size_t)(k.gcount ? k.gcount : 1) *
                                sizeof(uint32_t));
    uint32_t *nk =
        (uint32_t *)malloc((size_t)s.count * sizeof(uint32_t));
    if (!k.loc || !k.glob || !nk) {
        free(k.loc);
        free(k.glob);
        free(nk);
        opt_scan_free(&s);
        return false;
    }
    reset_all(&k);
    for (uint32_t i = 0; i < s.count; i++) {
        nk[i] = UINT32_MAX;
    }

    bool changed = false;
    for (uint32_t i = 0; i < s.count; i++) {
        OptIns *in = &s.ins[i];
        if (s.target[in->off]) {
            reset_all(&k);
        }

        switch (in->op) {
        case OP_GET_LOCAL: {
            uint32_t slot = opt_rd32(c->code + in->off + 1);
            if (slot < k.lcount && k.loc[slot] != UINT32_MAX) {
                nk[i] = k.loc[slot];
                (*propagated)++;
                changed = true;
            }
            break;
        }
        case OP_GET_GLOBAL: {
            uint32_t slot = opt_rd32(c->code + in->off + 1);
            if (slot < k.gcount && k.glob[slot] != UINT32_MAX) {
                nk[i] = k.glob[slot];
                (*propagated)++;
                changed = true;
            }
            break;
        }
        case OP_SET_LOCAL: {
            uint32_t slot = opt_rd32(c->code + in->off + 1);
            if (slot < k.lcount) {
                k.loc[slot] = const_before(c, &s, i);
            }
            break;
        }
        case OP_SET_GLOBAL: {
            uint32_t slot = opt_rd32(c->code + in->off + 1);
            if (slot < k.gcount) {
                k.glob[slot] = const_before(c, &s, i);
            }
            break;
        }
        case OP_CALL:
        case OP_INVOKE:
        case OP_INVOKE_STATIC:
        case OP_CALL_HOST:
        case OP_SPAWN:
        case OP_YIELD:
        case OP_CALL_VALUE:
        case OP_LOCK_BEGIN:
            reset_globals(&k);
            break;
        case OP_JUMP:
        case OP_RETURN:
        case OP_HALT:
            reset_all(&k);
            break;
        default:
            break;
        }
    }

    bool ok = false;
    if (changed) {
        ok = opt_rebuild(c, &s, NULL, nk, NULL);
    }
    free(k.loc);
    free(k.glob);
    free(nk);
    opt_scan_free(&s);
    return ok;
}
