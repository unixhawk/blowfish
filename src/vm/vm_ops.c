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

bool vm_op_binary(OpCode op, Value a, Value b, Value *out, const char **err) {
    switch (op) {
    case OP_ADD:
        if (both_int(a, b)) {
            *out = value_int(a.as.i + b.as.i);
            return true;
        }
        if (both_float(a, b)) {
            *out = value_float(a.as.f + b.as.f);
            return true;
        }
        *err = "cannot add values of different types";
        return false;

    case OP_SUB:
        if (both_int(a, b)) {
            *out = value_int(a.as.i - b.as.i);
            return true;
        }
        if (both_float(a, b)) {
            *out = value_float(a.as.f - b.as.f);
            return true;
        }
        *err = "cannot subtract values of different types";
        return false;

    case OP_MUL:
        if (both_int(a, b)) {
            *out = value_int(a.as.i * b.as.i);
            return true;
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

bool vm_add_stack(VM *vm, const char **err) {
    Value b = vm_pop(vm);
    Value a = vm_pop(vm);
    if (a.kind == V_STR && b.kind == V_STR) {
        uint32_t n = a.as.str.len + b.as.str.len;
        char *s = (char *)vm_alloc(vm, n ? n : 1);
        memcpy(s, a.as.str.s, a.as.str.len);
        memcpy(s + a.as.str.len, b.as.str.s, b.as.str.len);
        vm_push(vm, value_str(s, n));
        return true;
    }
    Value r;
    if (!vm_op_binary(OP_ADD, a, b, &r, err)) {
        return false;
    }
    vm_push(vm, r);
    return true;
}

bool vm_unary_stack(VM *vm, OpCode op, const char **err) {
    Value a = vm_pop(vm);
    Value r;
    if (!vm_op_unary(op, a, &r, err)) {
        return false;
    }
    vm_push(vm, r);
    return true;
}

bool vm_binary_pop(VM *vm, OpCode op, const char **err) {
    Value b = vm_pop(vm);
    Value a = vm_pop(vm);
    Value r;
    if (!vm_op_binary(op, a, b, &r, err)) {
        return false;
    }
    vm_push(vm, r);
    return true;
}

bool vm_op_unary(OpCode op, Value a, Value *out, const char **err) {
    if (op == OP_NEG) {
        if (a.kind == V_INT) {
            *out = value_int(-a.as.i);
            return true;
        }
        if (a.kind == V_FLOAT) {
            *out = value_float(-a.as.f);
            return true;
        }
        *err = "unary minus requires a number";
        return false;
    }
    if (op == OP_NOT) {
        if (a.kind == V_BOOL) {
            *out = value_bool(!a.as.b);
            return true;
        }
        *err = "`!` requires a bool";
        return false;
    }
    if (op == OP_BNOT) {
        return vm_op_bit_not(a, out, err);
    }
    *err = "unknown unary operator";
    return false;
}
