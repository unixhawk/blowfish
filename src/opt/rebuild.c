#include <stdlib.h>
#include <string.h>

#include "opt_internal.h"

bool opt_rebuild(Chunk *c, OptScan *s, const uint8_t *remove,
                 const uint32_t *newk, const uint32_t *newjump) {
    uint32_t n = c->count;
    uint8_t *old = c->code;
    uint8_t *nc = (uint8_t *)malloc(n ? n : 1);
    uint32_t *map =
        (uint32_t *)malloc(((size_t)n + 1) * sizeof(uint32_t));
    uint32_t *newoff =
        (uint32_t *)malloc((size_t)s->count * sizeof(uint32_t));
    if (!nc || !map || !newoff) {
        free(nc);
        free(map);
        free(newoff);
        return false;
    }
    for (uint32_t i = 0; i <= n; i++) {
        map[i] = UINT32_MAX;
    }

    uint32_t np = 0;
    for (uint32_t i = 0; i < s->count; i++) {
        if (remove && remove[i]) {
            continue;
        }
        OptIns *in = &s->ins[i];
        map[in->off] = np;
        newoff[i] = np;
        if (newk && newk[i] != UINT32_MAX) {
            nc[np] = (uint8_t)OP_CONST;
            opt_wr32(nc + np + 1, newk[i]);
            np += 5;
        } else if (newjump && newjump[i] != UINT32_MAX) {
            nc[np] = (uint8_t)OP_JUMP;
            np += 5;
        } else {
            memcpy(nc + np, old + in->off, in->len);
            np += in->len;
        }
    }
    map[n] = np;

    bool ok = true;
    for (uint32_t i = 0; i < s->count && ok; i++) {
        if (remove && remove[i]) {
            continue;
        }
        OptIns *in = &s->ins[i];
        uint32_t target = UINT32_MAX;
        if (newjump && newjump[i] != UINT32_MAX) {
            target = newjump[i];
        } else if (in->op == OP_JUMP || in->op == OP_JUMP_IF_FALSE ||
                   in->op == OP_TRY) {
            target = opt_rd32(old + in->off + 1);
        }
        if (target == UINT32_MAX) {
            continue;
        }
        if (target > n || map[target] == UINT32_MAX) {
            ok = false;
            break;
        }
        opt_wr32(nc + newoff[i] + 1, map[target]);
    }

    if (ok) {
        free(old);
        c->code = nc;
        c->count = np;
        c->cap = np;
    } else {
        free(nc);
    }
    free(map);
    free(newoff);
    return ok;
}
