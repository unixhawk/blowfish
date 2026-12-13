#include <stdlib.h>
#include <string.h>

#include "opt_internal.h"

static bool cond_value(Chunk *c, OptIns *a, bool *out) {
    if (a->op == OP_TRUE) {
        *out = true;
        return true;
    }
    if (a->op == OP_FALSE) {
        *out = false;
        return true;
    }
    if (a->op != OP_CONST) {
        return false;
    }
    uint32_t k = opt_rd32(c->code + a->off + 1);
    if (k >= c->ccount || c->consts[k].kind != V_BOOL) {
        return false;
    }
    *out = c->consts[k].as.b;
    return true;
}

static bool pushes_value(uint8_t op) {
    return op == OP_CONST || op == OP_TRUE || op == OP_FALSE ||
           op == OP_NIL;
}

static void mark_unreachable(OptScan *s, uint8_t *remove) {
    bool reachable = true;
    for (uint32_t i = 0; i < s->count; i++) {
        OptIns *in = &s->ins[i];
        if (s->target[in->off]) {
            reachable = true;
        }
        if (!reachable) {
            remove[i] = 1;
            continue;
        }
        if (in->op == OP_JUMP || in->op == OP_RETURN || in->op == OP_HALT) {
            reachable = false;
        }
    }
}

bool opt_dce_chunk(Chunk *c, uint32_t *removed) {
    OptScan s;
    if (!opt_scan_chunk(c, &s)) {
        return false;
    }

    uint8_t *remove = (uint8_t *)calloc(s.count ? s.count : 1, 1);
    uint32_t *newjump =
        (uint32_t *)malloc((s.count ? s.count : 1) * sizeof(uint32_t));
    if (!remove || !newjump) {
        free(remove);
        free(newjump);
        opt_scan_free(&s);
        return false;
    }
    for (uint32_t i = 0; i < s.count; i++) {
        newjump[i] = UINT32_MAX;
    }

    mark_unreachable(&s, remove);

    bool changed = false;
    for (uint32_t i = 0; i + 1 < s.count; i++) {
        if (remove[i] || remove[i + 1]) {
            continue;
        }
        OptIns *a = &s.ins[i];
        OptIns *b = &s.ins[i + 1];
        if (b->op == OP_POP && pushes_value(a->op) && !s.target[a->off] &&
            !s.target[b->off]) {
            remove[i] = 1;
            remove[i + 1] = 1;
            changed = true;
            continue;
        }
        if (b->op != OP_JUMP_IF_FALSE || s.target[a->off] ||
            s.target[b->off]) {
            continue;
        }
        bool cond = false;
        if (!cond_value(c, a, &cond)) {
            continue;
        }
        uint32_t target = opt_rd32(c->code + b->off + 1);
        if (cond) {
            remove[i] = 1;
            remove[i + 1] = 1;
        } else {
            newjump[i] = target;
            remove[i + 1] = 1;
        }
        changed = true;
        i++;
    }

    for (uint32_t i = 0; i + 1 < s.count; i++) {
        if (remove[i] || remove[i + 1] || s.ins[i].op != OP_JUMP ||
            s.target[s.ins[i].off]) {
            continue;
        }
        uint32_t t = opt_rd32(c->code + s.ins[i].off + 1);
        if (t == s.ins[i + 1].off) {
            remove[i] = 1;
            changed = true;
        }
    }

    for (uint32_t i = 0; i < s.count; i++) {
        if (remove[i]) {
            changed = true;
            (*removed)++;
        }
    }
    if (!changed) {
        free(remove);
        free(newjump);
        opt_scan_free(&s);
        return false;
    }

    bool ok = opt_rebuild(c, &s, remove, NULL, newjump);
    free(remove);
    free(newjump);
    opt_scan_free(&s);
    return ok;
}
