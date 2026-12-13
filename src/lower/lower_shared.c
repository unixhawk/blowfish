#include "lower_internal.h"

bool lower_object_builtin(L *l, StrId name, OpCode *op) {
    if (lower_name_is(l, name, "channel")) {
        *op = OP_CHANNEL;
        return true;
    }
    if (lower_name_is(l, name, "Shared")) {
        *op = OP_SHARED;
        return true;
    }
    if (lower_name_is(l, name, "atom")) {
        *op = OP_ATOM;
        return true;
    }
    return false;
}

bool lower_emit_order(L *l, AstNode *n) {
    static const char *const names[] = {"relaxed", "acquire", "release",
                                        "acqrel",  "seqcst"};
    if (n->kind != N_IDENT) {
        return false;
    }
    for (int i = 0; i < 5; i++) {
        if (lower_name_is(l, n->as.ident.name, names[i])) {
            emit_op(l, OP_CONST);
            emit_u32(l, add_const(l, value_int(i)));
            return true;
        }
    }
    return false;
}
