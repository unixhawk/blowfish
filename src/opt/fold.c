#include <stdlib.h>

#include "opt_internal.h"

bool opt_fold_chunk(Program *p, Chunk *ch, uint32_t *folds) {
    OptScan s;
    if (!opt_scan_chunk(ch, &s)) {
        return false;
    }

    uint8_t *remove = (uint8_t *)calloc(s.count ? s.count : 1, 1);
    uint32_t *nk =
        (uint32_t *)malloc((s.count ? s.count : 1) * sizeof(uint32_t));
    if (!remove || !nk) {
        free(remove);
        free(nk);
        opt_scan_free(&s);
        return false;
    }
    for (uint32_t i = 0; i < s.count; i++) {
        nk[i] = UINT32_MAX;
    }

    uint32_t found = 0;
    for (uint32_t i = 0; i < s.count;) {
        OptIns *a = &s.ins[i];
        if (a->op != OP_CONST) {
            i++;
            continue;
        }
        uint32_t ka = opt_rd32(ch->code + a->off + 1);
        if (ka >= ch->ccount) {
            i++;
            continue;
        }
        if (i + 1 < s.count &&
            (s.ins[i + 1].op == OP_NEG || s.ins[i + 1].op == OP_NOT) &&
            !s.target[s.ins[i + 1].off]) {
            Value r;
            if (opt_fold_unary((OpCode)s.ins[i + 1].op, ch->consts[ka],
                               &r)) {
                nk[i] = chunk_add_const(ch, r);
                remove[i + 1] = 1;
                found++;
                i += 2;
                continue;
            }
        }
        if (i + 2 < s.count && s.ins[i + 1].op == OP_CONST &&
            opt_is_bin(s.ins[i + 2].op) && !s.target[s.ins[i + 1].off] &&
            !s.target[s.ins[i + 2].off]) {
            uint32_t kb = opt_rd32(ch->code + s.ins[i + 1].off + 1);
            Value r;
            if (kb < ch->ccount &&
                opt_fold_binary(p, (OpCode)s.ins[i + 2].op, ch->consts[ka],
                                ch->consts[kb], &r)) {
                nk[i] = chunk_add_const(ch, r);
                remove[i + 1] = 1;
                remove[i + 2] = 1;
                found++;
                i += 3;
                continue;
            }
        }
        i++;
    }

    bool changed = false;
    if (found && opt_rebuild(ch, &s, remove, nk, NULL)) {
        *folds += found;
        changed = true;
    }
    free(remove);
    free(nk);
    opt_scan_free(&s);
    return changed;
}
