#include "verify_internal.h"

void verify_check_args(V *v, IdRange args) {
    for (uint32_t i = 0; i < args.count; i++) {
        AstNode *arg = &v->ast->nodes[v->ast->extra[args.start + i]];
        check_expr(v, arg->as.arg.value);
    }
}

void verify_call_arg_types(V *v, AstNode *call, Sym *sym) {
    if (sym->node == BLOW_NONE || sym->node >= v->ast->node_count) {
        return;
    }
    AstNode *fn = &v->ast->nodes[sym->node];
    IdRange params;

    if (fn->kind == N_FUNC) {
        params = fn->as.func.params;
    } else if (fn->kind == N_EXTERN) {
        params = fn->as.extern_.params;
    } else {
        return;
    }

    uint32_t n = call->as.call.args.count;
    for (uint32_t i = 0; i < n && i < params.count; i++) {
        NodeId pid = v->ast->extra[params.start + i];
        NodeId aid = v->ast->extra[call->as.call.args.start + i];
        AstNode *p = &v->ast->nodes[pid];
        AstNode *arg = &v->ast->nodes[aid];

        Ty want = ty_from_type(v, p->as.param.type);
        Ty got = infer_expr(v, arg->as.arg.value);
        if (!ty_assignable(v, want, got)) {
            char wb[64], gb[64];
            ty_display(v, want, wb, sizeof(wb));
            ty_display(v, got, gb, sizeof(gb));
            diag(v, "E0203", v->ast->nodes[arg->as.arg.value].span,
                 "argument %u: expected `%s`, got `%s`", i + 1, wb, gb);
        }
    }
}

