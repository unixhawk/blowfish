#include <stdlib.h>
#include <string.h>

#include "opt_internal.h"

bool opt_scan_chunk(Chunk *c, OptScan *s) {
    memset(s, 0, sizeof(*s));
    uint32_t n = c->count;
    if (n == 0) {
        return false;
    }
    s->ins = (OptIns *)malloc((size_t)n * sizeof(OptIns));
    s->target = (bool *)calloc((size_t)n + 1, 1);
    if (!s->ins || !s->target) {
        opt_scan_free(s);
        return false;
    }
    s->code_count = n;

    bool valid = true;
    for (uint32_t ip = 0; ip < n;) {
        int len = bytecode_instr_len((OpCode)c->code[ip]);
        if ((OpCode)c->code[ip] == OP_CLOSURE) {
            if (ip + 9 > n) {
                valid = false;
                break;
            }
            len = 9 + 4 * (int)opt_rd32(c->code + ip + 5);
        }
        if (len < 1 || ip + (uint32_t)len > n) {
            valid = false;
            break;
        }
        OptIns *in = &s->ins[s->count++];
        in->off = ip;
        in->op = c->code[ip];
        in->len = (uint32_t)len;
        if ((in->op == OP_JUMP || in->op == OP_JUMP_IF_FALSE ||
             in->op == OP_TRY) &&
            len == 5) {
            uint32_t t = opt_rd32(c->code + ip + 1);
            if (t > n) {
                valid = false;
                break;
            }
            s->target[t] = true;
        }
        ip += (uint32_t)len;
    }
    if (!valid) {
        opt_scan_free(s);
        return false;
    }
    return true;
}

void opt_scan_free(OptScan *s) {
    free(s->ins);
    free(s->target);
    memset(s, 0, sizeof(*s));
}
