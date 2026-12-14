#include <stdio.h>
#include <string.h>

#include "aot.h"

/* Collection and emission of lambda bodies. A lambda is an N_FUNC node that
 * is neither a top-level function nor a class method. */

static bool node_is_func(Aot *a, NodeId id) {
    for (uint32_t i = 0; i < a->nfuncs; i++) {
        if (a->funcs[i] == id) return true;
    }
    return false;
}

static bool node_is_method(Aot *a, NodeId id) {
    for (uint32_t i = 0; i < a->nmethods; i++) {
        if (a->methods[i].node == id) return true;
    }
    return false;
}

AotLambda *aot_find_lambda(Aot *a, NodeId node) {
    for (uint32_t i = 0; i < a->nlambdas; i++) {
        if (a->lambdas[i].node == node) return &a->lambdas[i];
    }
    return NULL;
}

bool aot_collect_lambdas(Aot *a) {
    for (NodeId i = 0; i < a->ast->node_count; i++) {
        AstNode *n = &a->ast->nodes[i];
        if (n->kind != N_FUNC) continue;
        if (node_is_func(a, i) || node_is_method(a, i)) continue;
        if (a->nlambdas == AOT_MAX_LAMBDA) {
            aot_error(a, n->span, "too many function values for the AOT core");
            return false;
        }
        if (!n->as.func.has_ret) {
            aot_error(a, n->span,
                      "AOT function values need an explicit return type");
            return false;
        }
        AotType ret = aot_type(a, n->as.func.ret);
        AotType pt[AOT_MAX_PARAM];
        uint32_t np = n->as.func.params.count;
        if (np > AOT_MAX_PARAM) {
            aot_error(a, n->span,
                      "unsupported function value signature in the AOT core");
            return false;
        }
        for (uint32_t k = 0; k < np; k++) {
            NodeId pid = a->ast->extra[n->as.func.params.start + k];
            pt[k] = aot_type(a, a->ast->nodes[pid].as.param.type);
        }
        if (!aot_sig_ok(ret, pt, np)) {
            aot_error(a, n->span,
                      "unsupported function value signature in the AOT core");
            return false;
        }
        int si = aot_sig_add(a, ret, pt, np);
        if (si < 0) {
            aot_error(a, n->span, "too many function signatures in the AOT core");
            return false;
        }
        AotLambda *l = &a->lambdas[a->nlambdas];
        memset(l, 0, sizeof(*l));
        l->node = i;
        snprintf(l->cname, sizeof(l->cname), "lam%u", a->nlambdas);
        l->sig = (uint32_t)si;
        l->type = (AotType)(AOT_FUNC_BASE + si);
        a->nlambdas++;
    }
    return true;
}

bool aot_emit_lambdas(Aot *a) {
    /* A parent lambda node follows its nested lambdas in the AST, so walking
     * backwards emits the outer body (which prepares nested capture layouts)
     * before any nested body. */
    for (uint32_t k = a->nlambdas; k > 0; k--) {
        uint32_t i = k - 1;
        AotLambda *l = &a->lambdas[i];
        AstNode *f = &a->ast->nodes[l->node];
        AotSig *s = &a->sigs[l->sig];
        a->vcounter = 0;
        a->nsyms = 0;
        a->current_ret = s->ret;
        a->ntry = 0;
        a->nloops = 0;
        a->volatile_locals = aot_has_try(a, f->as.func.body);
        if (!f->as.func.expr_body) aot_plan_strbufs(a, f->as.func.body);
        fputs("static ", a->out);
        fputs(s->ret == AOT_VOID ? "void" : aot_ctype(a, s->ret), a->out);
        fprintf(a->out, " %s(AotFn *self", l->cname);
        for (uint32_t p = 0; p < f->as.func.params.count; p++) {
            NodeId pid = a->ast->extra[f->as.func.params.start + p];
            AstNode *pn = &a->ast->nodes[pid];
            AotSym *sym = aot_declare(a, pn->as.param.name, s->pt[p]);
            if (!sym) return false;
            fprintf(a->out, ", %s %s", aot_ctype(a, s->pt[p]), sym->cname);
        }
        fputs(") {\n", a->out);
        if (!l->ncap) fputs("    (void)self;\n", a->out);
        if (!aot_lambda_bind_caps(a, l)) return false;
        bool ok;
        if (f->as.func.expr_body) {
            AotType t;
            fputs("    return ", a->out);
            ok = aot_expr(a, f->as.func.body_expr, &t);
            fputs(";\n", a->out);
        } else {
            ok = aot_block(a, f->as.func.body);
        }
        fputs("}\n\n", a->out);
        if (!ok) return false;
    }
    return true;
}
