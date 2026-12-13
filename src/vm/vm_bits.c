#include "vm_internal.h"

static bool ints(Value a, Value b) {
    return a.kind == V_INT && b.kind == V_INT;
}

bool vm_op_bit_binary(OpCode op, Value a, Value b, Value *out,
                      const char **err) {
    if (!ints(a, b)) {
        *err = "bitwise operators require two integers";
        return false;
    }
    switch (op) {
    case OP_BAND:
        *out = value_int(a.as.i & b.as.i);
        return true;
    case OP_BOR:
        *out = value_int(a.as.i | b.as.i);
        return true;
    case OP_BXOR:
        *out = value_int(a.as.i ^ b.as.i);
        return true;
    case OP_SHL:
        if (b.as.i < 0 || b.as.i >= 64) {
            *err = "shift count out of range";
            return false;
        }
        *out = value_int((int64_t)((uint64_t)a.as.i << b.as.i));
        return true;
    case OP_SHR:
        if (b.as.i < 0 || b.as.i >= 64) {
            *err = "shift count out of range";
            return false;
        }
        *out = value_int(a.as.i < 0 ? ~(~a.as.i >> b.as.i)
                                    : a.as.i >> b.as.i);
        return true;
    default:
        *err = "unknown bitwise operator";
        return false;
    }
}

bool vm_op_bit_not(Value a, Value *out, const char **err) {
    if (a.kind != V_INT) {
        *err = "`~` requires an integer";
        return false;
    }
    *out = value_int(~a.as.i);
    return true;
}
