#include "lower_internal.h"

static bool compile_worker(L *l, AstNode *n, OpCode op, const char *what) {
    AstNode *call = &l->ast->nodes[n->as.unary.operand];
    if (call->kind != N_CALL) {
        diag_l(l, "E0400", n->span, "%s expects a function call", what);
        return false;
    }
    AstNode *callee = &l->ast->nodes[call->as.call.callee];
    int fi = callee->kind == N_IDENT ? func_find(l, callee->as.ident.name)
                                     : -1;
    if (fi < 0) {
        diag_l(l, "E0400", n->span, "%s supports named functions only",
               what);
        return false;
    }
    if (l->funcs[fi].external) {
        char nb[64];
        lower_name_buf(l, callee->as.ident.name, nb, sizeof(nb));
        diag_l(l, "E0400", n->span,
               "%s cannot target extern function `%s`", what, nb);
        return false;
    }
    uint32_t argc = call->as.call.args.count;
    for (uint32_t i = 0; i < argc; i++) {
        NodeId aid = l->ast->extra[call->as.call.args.start + i];
        compile_expr(l, l->ast->nodes[aid].as.arg.value);
    }
    emit_op(l, op);
    emit_u32(l, l->funcs[fi].chunk);
    emit_u32(l, argc);
    return true;
}

bool compile_spawn(L *l, AstNode *n) {
    return compile_worker(l, n, OP_SPAWN, "spawn");
}

bool compile_thread(L *l, AstNode *n) {
    return compile_worker(l, n, OP_THREAD, "thread");
}

bool compile_worker_expr(L *l, AstNode *n, TokenKind op) {
    return op == TK_KW_SPAWN ? compile_spawn(l, n) : compile_thread(l, n);
}
