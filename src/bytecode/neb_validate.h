#ifndef BLOW_NEB_VALIDATE_H
#define BLOW_NEB_VALIDATE_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#include "bytecode.h"

/*
 * Structural validation for bytecode loaded from .neb. The loader never
 * trusts indices stored in the file: every operand that selects a constant,
 * slot, chunk, name, or jump target is checked before the VM can execute it.
 * Kept header-only so the loader and the runner build without new objects.
 */

static uint32_t neb_rd32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
           ((uint32_t)p[3] << 24);
}

/* Length of the instruction at pc, including the variable-size OP_CLOSURE. */
static bool neb_op_len(const Chunk *c, uint32_t pc, uint32_t *out) {
    uint8_t op = c->code[pc];
    if (op > OP_HALT) {
        return false;
    }
    uint32_t n = (uint32_t)bytecode_instr_len((OpCode)op);
    if (op == OP_CLOSURE) {
        if (c->count - pc < 9) {
            return false;
        }
        uint32_t cnt = neb_rd32(c->code + pc + 5);
        if (cnt > (c->count - pc - 9) / 4) {
            return false;
        }
        n = 9 + 4 * cnt;
    }
    if (n > c->count - pc) {
        return false;
    }
    *out = n;
    return true;
}

#define NEB_BAD(msg)                                                           \
    do {                                                                       \
        snprintf(err, cap, "invalid bytecode: %s", msg);                       \
        ok = false;                                                            \
    } while (0)

static bool neb_validate_chunk(Program *p, uint32_t ci, char *err,
                               size_t cap) {
    Chunk *c = &p->chunks[ci];
    bool ok = true;
    if (c->arity < 0 || c->local_count < 0 || c->arity > c->local_count) {
        NEB_BAD("bad arity/local count");
    }
    uint8_t *starts = ok ? (uint8_t *)calloc((size_t)c->count + 1, 1) : NULL;
    if (ok && !starts) {
        snprintf(err, cap, "out of memory");
        ok = false;
    }
    uint32_t pc = 0;
    while (ok && pc < c->count) {
        uint32_t len = 0;
        if (!neb_op_len(c, pc, &len)) {
            NEB_BAD("truncated instruction");
            break;
        }
        starts[pc] = 1;
        OpCode op = (OpCode)c->code[pc];
        uint32_t a = len >= 5 ? neb_rd32(c->code + pc + 1) : 0;
        uint32_t b = len >= 9 ? neb_rd32(c->code + pc + 5) : 0;
        switch (op) {
        case OP_CONST:
            if (a >= c->ccount) NEB_BAD("constant index");
            break;
        case OP_GET_LOCAL:
        case OP_SET_LOCAL:
            if (a >= (uint32_t)c->local_count) NEB_BAD("local slot");
            break;
        case OP_GET_GLOBAL:
        case OP_SET_GLOBAL:
            if (a >= p->global_count) NEB_BAD("global slot");
            break;
        case OP_CALL:
        case OP_SPAWN:
        case OP_THREAD:
            if (a >= p->count) NEB_BAD("chunk index");
            break;
        case OP_CLOSURE:
            if (a >= p->count) {
                NEB_BAD("chunk index");
                break;
            }
            for (uint32_t k = 0; k < b; k++) {
                uint32_t slot = neb_rd32(c->code + pc + 9 + 4 * k);
                if (slot >= (uint32_t)c->local_count) {
                    NEB_BAD("capture slot");
                    break;
                }
            }
            break;
        case OP_INVOKE:
        case OP_CALL_HOST:
        case OP_FIELD_GET:
        case OP_FIELD_SET:
            if (a >= p->name_count) NEB_BAD("name index");
            break;
        case OP_INVOKE_STATIC:
            if (a >= p->name_count || b >= p->name_count) NEB_BAD("name index");
            break;
        case OP_NEW:
            if (a >= p->name_count) NEB_BAD("name index");
            break;
        case OP_ENUM_IS:
            if ((a != UINT32_MAX && a >= p->name_count) ||
                b >= p->name_count) NEB_BAD("name index");
            break;
        case OP_NEW_ENUM:
            if (a >= p->name_count || b >= p->name_count) NEB_BAD("name index");
            break;
        case OP_RANGE:
            if (a >= c->ccount || b >= c->ccount ||
                neb_rd32(c->code + pc + 9) >= p->name_count) {
                NEB_BAD("range operand");
            }
            break;
        case OP_JUMP:
        case OP_JUMP_IF_FALSE:
        case OP_TRY:
            if (a > c->count) NEB_BAD("jump target");
            break;
        default:
            break;
        }
        pc += len;
    }
    for (pc = 0; ok && pc < c->count;) {
        uint32_t len = 0;
        (void)neb_op_len(c, pc, &len);
        OpCode op = (OpCode)c->code[pc];
        if ((op == OP_JUMP || op == OP_JUMP_IF_FALSE || op == OP_TRY) &&
            len >= 5) {
            uint32_t t = neb_rd32(c->code + pc + 1);
            if (t != c->count && !starts[t]) {
                NEB_BAD("jump into the middle of an instruction");
            }
        }
        pc += len;
    }
    free(starts);
    return ok;
}

static bool neb_validate_program(Program *p, char *err, size_t cap) {
    bool ok = true;
    for (uint32_t i = 0; ok && i < p->count; i++) {
        ok = neb_validate_chunk(p, i, err, cap);
    }
    for (uint32_t i = 0; ok && i < p->method_count; i++) {
        MethodDesc *m = &p->methods[i];
        if (m->class_name >= p->name_count ||
            m->method_name >= p->name_count || m->chunk >= p->count ||
            m->arity < 0 || m->arity > p->chunks[m->chunk].local_count) {
            NEB_BAD("method table");
        }
    }
    for (uint32_t i = 0; ok && i < p->field_count; i++) {
        if (p->fields[i].class_name >= p->name_count ||
            p->fields[i].field_name >= p->name_count) {
            NEB_BAD("field table");
        }
    }
    return ok;
}

#endif /* BLOW_NEB_VALIDATE_H */
