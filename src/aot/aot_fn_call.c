#include <stdio.h>

#include "aot.h"

bool aot_func_call(Aot *a, AstNode *call, AotType ftype, AotType *type) {
    AotSig *s = aot_sig(a, ftype);
    if (!s) { aot_error(a, call->span, "bad function value type"); return false; }
    if (call->as.call.args.count != s->nparams) {
        aot_error(a, call->span, "wrong number of arguments for function value");
        return false;
    }
    AstNode *c = &a->ast->nodes[call->as.call.callee];
    fprintf(a->out, "aot_inv%d(", (int)(ftype - AOT_FUNC_BASE));
    if (c->kind == N_IDENT) {
        AotSym *sym = aot_find(a, c->as.ident.name);
        if (!sym) {
            aot_error(a, call->span, "unknown function value");
            return false;
        }
        fputs(sym->cname, a->out);
    } else if (c->kind == N_FUNC) {
        if (!aot_lambda_expr(a, call->as.call.callee, type)) return false;
    } else {
        aot_error(a, call->span, "unsupported function value callee");
        return false;
    }
    for (uint32_t i = 0; i < s->nparams; i++) {
        NodeId aid = a->ast->extra[call->as.call.args.start + i];
        NodeId eid = a->ast->nodes[aid].as.arg.value;
        AotType at;
        fputs(", ", a->out);
        if (!aot_expr_as(a, eid, s->pt[i], &at)) return false;
    }
    fputc(')', a->out);
    *type = s->ret;
    return true;
}
