#ifndef BLOW_OPT_INTERNAL_H
#define BLOW_OPT_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "bytecode.h"

typedef struct {
    uint32_t off;
    uint8_t  op;
    uint32_t len;
} OptIns;

typedef struct {
    OptIns  *ins;
    uint32_t count;
    uint32_t code_count;
    bool    *target; /* size code_count + 1 */
} OptScan;

static inline uint32_t opt_rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline void opt_wr32(uint8_t *p, uint32_t v) {
    for (int i = 0; i < 4; i++) {
        p[i] = (uint8_t)(v >> (8 * i));
    }
}

bool opt_scan_chunk(Chunk *c, OptScan *s);
void opt_scan_free(OptScan *s);

/* remove[i] = 1; newk[i] = index în pool sau UINT32_MAX;
   newjump[i] = țintă veche sau UINT32_MAX. */
bool opt_rebuild(Chunk *c, OptScan *s, const uint8_t *remove,
                 const uint32_t *newk, const uint32_t *newjump);

bool opt_fold_chunk(Program *p, Chunk *c, uint32_t *folds);
bool opt_dce_chunk(Chunk *c, uint32_t *removed);
bool opt_thread_chunk(Chunk *c, uint32_t *threaded);
bool opt_propagate_chunk(Program *p, Chunk *c, uint32_t *propagated);

bool opt_is_bin(uint8_t op);
bool opt_fold_unary(OpCode op, Value a, Value *out);
bool opt_fold_binary(Program *p, OpCode op, Value a, Value b, Value *out);

#endif /* BLOW_OPT_INTERNAL_H */
