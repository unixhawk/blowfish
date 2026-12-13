#include <stdlib.h>

#include "opt_internal.h"

bool opt_thread_chunk(Chunk *c, uint32_t *threaded) {
    OptScan s;
    if (!opt_scan_chunk(c, &s)) {
        return false;
    }
    uint32_t *index =
        (uint32_t *)malloc(((size_t)c->count + 1) * sizeof(uint32_t));
    if (!index) {
        opt_scan_free(&s);
        return false;
    }
    for (uint32_t i = 0; i <= c->count; i++) {
        index[i] = UINT32_MAX;
    }
    for (uint32_t i = 0; i < s.count; i++) {
        index[s.ins[i].off] = i;
    }

    bool changed = false;
    for (uint32_t i = 0; i < s.count; i++) {
        OptIns *in = &s.ins[i];
        if (in->op != OP_JUMP && in->op != OP_JUMP_IF_FALSE) {
            continue;
        }
        uint32_t target = opt_rd32(c->code + in->off + 1);
        uint32_t final = target;
        for (int depth = 0; depth < 32; depth++) {
            if (final >= c->count || index[final] == UINT32_MAX) {
                break;
            }
            OptIns *next = &s.ins[index[final]];
            if (next->op != OP_JUMP) {
                break;
            }
            uint32_t jump = opt_rd32(c->code + final + 1);
            if (jump == final) {
                break;
            }
            final = jump;
        }
        if (final != target) {
            opt_wr32(c->code + in->off + 1, final);
            (*threaded)++;
            changed = true;
        }
    }

    free(index);
    opt_scan_free(&s);
    return changed;
}
