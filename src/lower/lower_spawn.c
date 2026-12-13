#include "lower_internal.h"

bool compile_spawn(L *l, AstNode *n) {
    AstNode *call = &l->ast->nodes[n->as.unary.operand];
    if (call->kind != N_CALL) {
        diag_l(l, "E0400", n->span, "spawn expects a function call");
        return false;
    }
    AstNode *callee = &l->ast->nodes[call->as.call.callee];
    int fi = callee->kind == N_IDENT ? func_find(l, callee->as.ident.name)
                                     : -1;
    if (fi < 0) {
        diag_l(l, "E0400", n->span, "spawn supports named functions only");
        return false;
    }
    uint32_t argc = call->as.call.args.count;
    for (uint32_t i = 0; i < argc; i++) {
        NodeId aid = l->ast->extra[call->as.call.args.start + i];
        compile_expr(l, l->ast->nodes[aid].as.arg.value);
    }
    emit_op(l, OP_SPAWN);
    emit_u32(l, l->funcs[fi].chunk);
    emit_u32(l, argc);
    return true;
}
