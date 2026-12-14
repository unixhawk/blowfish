#include <string.h>

#include "vm_internal.h"

bool vm_op_cast(VM *vm, int kind, bool *thrown, const char **err);

bool vm_add_stack(VM *vm, const char **err) {
    Value b = vm_pop(vm);
    Value a = vm_pop(vm);
    if (a.kind == V_PTR && b.kind == V_INT) {
        Value r;
        if (!vm_ptr_arith(vm, a, b.as.i, &r, err)) {
            return false;
        }
        vm_push(vm, r);
        return true;
    }
    if (a.kind == V_STR && b.kind == V_STR) {
        size_t n = (size_t)a.as.str.len + (size_t)b.as.str.len;
        if (n > UINT32_MAX) {
            *err = "concatenated string is too long";
            return false;
        }
        char *s = (char *)vm_alloc(vm, n ? n : 1);
        memcpy(s, a.as.str.s, a.as.str.len);
        memcpy(s + a.as.str.len, b.as.str.s, b.as.str.len);
        vm_push(vm, value_str(s, (uint32_t)n));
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

bool vm_op_unary(OpCode op, Value a, Value *out, const char **err) {
    if (op == OP_NEG) {
        if (a.kind == V_INT) {
            if (a.as.i == INT64_MIN) {
                *err = "integer overflow in negation";
                return false;
            }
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

bool vm_op_immediate(VM *vm, OpCode op, Chunk *c, uint32_t *ip,
                     bool *thrown, const char **err) {
    if (op == OP_CAST) {
        int kind = (int)c->code[(*ip)++];
        return vm_op_cast(vm, kind, thrown, err);
    }
    if (op == OP_PTR_CAST) {
        return vm_op_ptr_cast(vm, c->code[(*ip)++], err);
    }
    uint32_t lo = vm_read_u32(c, ip);
    uint32_t hi = vm_read_u32(c, ip);
    uint32_t name = vm_read_u32(c, ip);
    return vm_op_range(vm, c, lo, hi, name, thrown, err);
}

bool vm_binary_pop(VM *vm, OpCode op, const char **err) {
    Value b = vm_pop(vm);
    Value a = vm_pop(vm);
    if ((op == OP_ADD || op == OP_SUB) && a.kind == V_PTR &&
        b.kind == V_INT) {
        Value r;
        if (op == OP_SUB && b.as.i == INT64_MIN) {
            *err = "pointer arithmetic overflow";
            return false;
        }
        int64_t delta = op == OP_ADD ? b.as.i : -b.as.i;
        if (!vm_ptr_arith(vm, a, delta, &r, err)) {
            return false;
        }
        vm_push(vm, r);
        return true;
    }
    Value r;
    if (!vm_op_binary(op, a, b, &r, err)) {
        return false;
    }
    vm_push(vm, r);
    return true;
}
