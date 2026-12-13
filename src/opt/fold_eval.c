#include <string.h>

#include "opt_internal.h"

bool opt_is_bin(uint8_t op) {
    switch ((OpCode)op) {
    case OP_ADD:
    case OP_SUB:
    case OP_MUL:
    case OP_DIV:
    case OP_MOD:
    case OP_LT:
    case OP_LE:
    case OP_GT:
    case OP_GE:
    case OP_EQ:
    case OP_NE:
    case OP_BAND:
    case OP_BOR:
    case OP_BXOR:
    case OP_SHL:
    case OP_SHR:
        return true;
    default:
        return false;
    }
}

bool opt_fold_unary(OpCode op, Value a, Value *out) {
    if (op == OP_NEG) {
        if (a.kind == V_INT) {
            if (a.as.i == INT64_MIN) {
                return false;
            }
            *out = value_int(-a.as.i);
            return true;
        }
        if (a.kind == V_FLOAT) {
            *out = value_float(-a.as.f);
            return true;
        }
        return false;
    }
    if (op == OP_NOT && a.kind == V_BOOL) {
        *out = value_bool(!a.as.b);
        return true;
    }
    if (op == OP_BNOT && a.kind == V_INT) {
        *out = value_int(~a.as.i);
        return true;
    }
    return false;
}

bool opt_fold_binary(Program *p, OpCode op, Value a, Value b, Value *out) {
    if (op == OP_ADD && a.kind == V_STR && b.kind == V_STR) {
        uint32_t n = a.as.str.len + b.as.str.len;
        char *s = program_alloc_string(p, n);
        memcpy(s, a.as.str.s, a.as.str.len);
        memcpy(s + a.as.str.len, b.as.str.s, b.as.str.len);
        *out = value_str(s, n);
        return true;
    }
    if (op == OP_EQ || op == OP_NE) {
        bool eq = value_equal(a, b);
        *out = value_bool(op == OP_EQ ? eq : !eq);
        return true;
    }
    if (a.kind != b.kind) {
        return false;
    }
    if (a.kind == V_INT) {
        int64_t x = a.as.i, y = b.as.i;
        int64_t r = 0;
        switch (op) {
        case OP_ADD:
            if (__builtin_add_overflow(x, y, &r)) return false;
            *out = value_int(r);
            return true;
        case OP_SUB:
            if (__builtin_sub_overflow(x, y, &r)) return false;
            *out = value_int(r);
            return true;
        case OP_MUL:
            if (__builtin_mul_overflow(x, y, &r)) return false;
            *out = value_int(r);
            return true;
        case OP_DIV:
            if (y == 0 || (x == INT64_MIN && y == -1)) return false;
            *out = value_int(x / y);
            return true;
        case OP_MOD:
            if (y == 0 || (x == INT64_MIN && y == -1)) return false;
            *out = value_int(x % y);
            return true;
        case OP_LT: *out = value_bool(x < y); return true;
        case OP_LE: *out = value_bool(x <= y); return true;
        case OP_GT: *out = value_bool(x > y); return true;
        case OP_GE: *out = value_bool(x >= y); return true;
        case OP_BAND: *out = value_int(x & y); return true;
        case OP_BOR: *out = value_int(x | y); return true;
        case OP_BXOR: *out = value_int(x ^ y); return true;
        case OP_SHL:
            if (y < 0 || y >= 64) return false;
            *out = value_int((int64_t)((uint64_t)x << y));
            return true;
        case OP_SHR:
            if (y < 0 || y >= 64) return false;
            *out = value_int(x < 0 ? ~(~x >> y) : x >> y);
            return true;
        default: return false;
        }
    }
    if (a.kind == V_FLOAT) {
        double x = a.as.f, y = b.as.f;
        switch (op) {
        case OP_ADD: *out = value_float(x + y); return true;
        case OP_SUB: *out = value_float(x - y); return true;
        case OP_MUL: *out = value_float(x * y); return true;
        case OP_DIV: *out = value_float(x / y); return true;
        case OP_LT: *out = value_bool(x < y); return true;
        case OP_LE: *out = value_bool(x <= y); return true;
        case OP_GT: *out = value_bool(x > y); return true;
        case OP_GE: *out = value_bool(x >= y); return true;
        default: return false;
        }
    }
    return false;
}
