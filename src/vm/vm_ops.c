#include <string.h>

#include "vm_internal.h"

static bool both_int(Value a, Value b) {
    return a.kind == V_INT && b.kind == V_INT;
}

static bool both_float(Value a, Value b) {
    return a.kind == V_FLOAT && b.kind == V_FLOAT;
}

static bool numeric_pair(Value a, Value b) {
    return both_int(a, b) || both_float(a, b);
}

/* Checked integer arithmetic: overflow becomes a runtime error instead of
 * undefined behaviour. */
static bool int_add(Value a, Value b, Value *out, const char **err) {
    int64_t r;
    if (__builtin_add_overflow(a.as.i, b.as.i, &r)) {
        *err = "integer overflow in addition";
        return false;
    }
    *out = value_int(r);
    return true;
}

static bool int_sub(Value a, Value b, Value *out, const char **err) {
    int64_t r;
    if (__builtin_sub_overflow(a.as.i, b.as.i, &r)) {
        *err = "integer overflow in subtraction";
        return false;
    }
    *out = value_int(r);
    return true;
}

static bool int_mul(Value a, Value b, Value *out, const char **err) {
    int64_t r;
    if (__builtin_mul_overflow(a.as.i, b.as.i, &r)) {
        *err = "integer overflow in multiplication";
        return false;
    }
    *out = value_int(r);
    return true;
}

bool vm_op_binary(OpCode op, Value a, Value b, Value *out, const char **err) {
    switch (op) {
    case OP_ADD:
        if (both_int(a, b)) {
            return int_add(a, b, out, err);
        }
        if (both_float(a, b)) {
            *out = value_float(a.as.f + b.as.f);
            return true;
        }
        *err = "cannot add values of different types";
        return false;

    case OP_SUB:
        if (both_int(a, b)) {
            return int_sub(a, b, out, err);
        }
        if (both_float(a, b)) {
            *out = value_float(a.as.f - b.as.f);
            return true;
        }
        *err = "cannot subtract values of different types";
        return false;

    case OP_MUL:
        if (both_int(a, b)) {
            return int_mul(a, b, out, err);
        }
        if (both_float(a, b)) {
            *out = value_float(a.as.f * b.as.f);
            return true;
        }
        *err = "cannot multiply values of different types";
        return false;

    case OP_DIV:
        if (both_int(a, b)) {
            if (b.as.i == 0) {
                *err = "division by zero";
                return false;
            }
            if (a.as.i == INT64_MIN && b.as.i == -1) {
                *err = "integer overflow in division";
                return false;
            }
            *out = value_int(a.as.i / b.as.i);
            return true;
        }
        if (both_float(a, b)) {
            *out = value_float(a.as.f / b.as.f);
            return true;
        }
        *err = "cannot divide values of different types";
        return false;

    case OP_MOD:
        if (both_int(a, b)) {
            if (b.as.i == 0) {
                *err = "division by zero";
                return false;
            }
            if (a.as.i == INT64_MIN && b.as.i == -1) {
                *err = "integer overflow in modulo";
                return false;
            }
            *out = value_int(a.as.i % b.as.i);
            return true;
        }
        *err = "modulo requires two integers";
        return false;

    case OP_BAND:
    case OP_BOR:
    case OP_BXOR:
    case OP_SHL:
    case OP_SHR:
        return vm_op_bit_binary(op, a, b, out, err);

    case OP_LT:
    case OP_LE:
    case OP_GT:
    case OP_GE:
        if (!numeric_pair(a, b)) {
            *err = "comparison requires two numbers of the same type";
            return false;
        }
        if (a.kind == V_INT) {
            *out = value_bool(op == OP_LT   ? a.as.i < b.as.i
                              : op == OP_LE ? a.as.i <= b.as.i
                              : op == OP_GT ? a.as.i > b.as.i
                                            : a.as.i >= b.as.i);
        } else {
            *out = value_bool(op == OP_LT   ? a.as.f < b.as.f
                              : op == OP_LE ? a.as.f <= b.as.f
                              : op == OP_GT ? a.as.f > b.as.f
                                            : a.as.f >= b.as.f);
        }
        return true;

    case OP_EQ:
        *out = value_bool(value_equal(a, b));
        return true;

    case OP_NE:
        *out = value_bool(!value_equal(a, b));
        return true;

    default:
        *err = "unknown binary operator";
        return false;
    }
}

typedef struct { int64_t lo, hi; } CastLim;

static const CastLim CAST_LIM[] = {
    {-128, 127}, {-32768, 32767}, {INT32_MIN, INT32_MAX},
    {INT64_MIN, INT64_MAX}, {0, 255}, {0, 65535},
    {0, 4294967295LL}, {0, INT64_MAX}, {0, INT64_MAX},
};

bool vm_op_cast(VM *vm, int kind, bool *thrown, const char **err) {
    *thrown = false;
    Value v = vm_pop(vm);
    if (v.kind != V_INT && v.kind != V_FLOAT) {
        *err = "cast requires a numeric value";
        return false;
    }
    if (kind == CAST_F32 || kind == CAST_F64) {
        double d = v.kind == V_INT ? (double)v.as.i : v.as.f;
        if (kind == CAST_F32) d = (double)(float)d;
        vm_push(vm, value_float(d));
        return true;
    }
    if (kind < CAST_I8 || kind > CAST_USIZE) {
        *err = "unknown cast target";
        return false;
    }
    const CastLim *lim = &CAST_LIM[kind - CAST_I8];
    int64_t r = v.as.i;
    bool over = v.kind == V_FLOAT &&
                !(v.as.f >= -9223372036854775808.0 &&
                  v.as.f < 9223372036854775808.0);
    if (!over && v.kind == V_FLOAT) r = (int64_t)v.as.f;
    if (over || r < lim->lo || r > lim->hi) {
        static const char m[] = "integer out of range in cast";
        *thrown = vm_throw(vm, value_str(m, sizeof(m) - 1), err);
        return *thrown;
    }
    vm_push(vm, value_int(r));
    return true;
}
