#include "lower_internal.h"

static bool lower_object_builtin(L *l, StrId name, OpCode *op) {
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

bool lower_object_ctor(L *l, AstNode *n, StrId name, uint32_t argc) {
    OpCode op;
    if (!lower_object_builtin(l, name, &op)) {
        return false;
    }
    if (argc != 1) {
        diag_l(l, "E0204", n->span, "constructor expects one argument");
        return true;
    }
    for (uint32_t i = 0; i < n->as.call.args.count; i++) {
        NodeId aid = l->ast->extra[n->as.call.args.start + i];
        compile_expr(l, l->ast->nodes[aid].as.arg.value);
    }
    emit_op(l, op);
    return true;
}

void lower_register_externs(L *l, NodeId program) {
    AstNode *prog = &l->ast->nodes[program];
    for (uint32_t i = 0; i < prog->as.program.decls.count; i++) {
        NodeId id = l->ast->extra[prog->as.program.decls.start + i];
        AstNode *n = &l->ast->nodes[id];
        if (n->kind != N_EXTERN) {
            continue;
        }
        func_register(l, n->as.extern_.name, 0,
                      (int)n->as.extern_.params.count, id);
        l->funcs[l->fcount - 1].external = true;
    }
}

bool lower_extern_call(L *l, AstNode *n, StrId name, uint32_t argc) {
    int fi = func_find(l, name);
    if (fi < 0 || !l->funcs[fi].external) {
        return false;
    }
    for (uint32_t i = 0; i < n->as.call.args.count; i++) {
        NodeId aid = l->ast->extra[n->as.call.args.start + i];
        compile_expr(l, l->ast->nodes[aid].as.arg.value);
    }
    emit_op(l, OP_CALL_HOST);
    emit_u32(l, lower_name_id(l, name));
    emit_u32(l, argc);
    return true;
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
