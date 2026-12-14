#include "lower_internal.h"

bool lower_select(L *l, AstNode *call, AstNode *callee, uint32_t argc) {
    if (!lower_name_is(l, callee->as.ident.name, "select")) return false;
    if (argc != 1 && argc != 2) {
        diag_l(l, "E0204", call->span,
               "`select` expects cases and an optional timeout");
        return true;
    }
    for (uint32_t i = 0; i < call->as.call.args.count; i++) {
        NodeId aid = l->ast->extra[call->as.call.args.start + i];
        compile_expr(l, l->ast->nodes[aid].as.arg.value);
    }
    emit_op(l, OP_SELECT);
    emit_u32(l, argc);
    return true;
}
