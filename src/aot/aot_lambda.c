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

static int cap_kind(AotType t) {
    if (t == AOT_STRING) return 2;
    if (t == AOT_FLOAT) return 1;
    return 0;
}

static const char *cap_array(int kind) {
    return kind == 2 ? "cs" : kind == 1 ? "cf" : "ci";
}

/* Resolves the free names of the lambda against the enclosing scope and
 * records the capture layout on the lambda. */
static bool lambda_caps(Aot *a, NodeId id, AotLambda *l) {
    AstNode *f = &a->ast->nodes[id];
    StrId names[16];
    uint32_t nn = 0;
    if (!aot_capture_names(a, f, names, &nn)) return false;
    uint32_t next[3] = {0, 0, 0};
    l->ncap = 0;
    for (uint32_t i = 0; i < nn; i++) {
        AotSym *s = aot_find(a, names[i]);
        if (!s) {
            if (aot_find_func(a, names[i]) >= 0 ||
                aot_find_class(a, names[i]) || aot_find_enum(a, names[i]) ||
                aot_find_iface(a, names[i]) || aot_builtin_name(a, names[i])) {
                continue;
            }
            aot_error(a, f->span,
                      "function value refers to an unknown or unsupported name");
            return false;
        }
        if (s->type != AOT_INT && s->type != AOT_BOOL &&
            s->type != AOT_FLOAT && s->type != AOT_STRING) {
            aot_error(a, f->span,
                      "AOT function values capture scalar and string locals only");
            return false;
        }
        if (l->ncap == AOT_MAX_CAP) {
            aot_error(a, f->span, "too many captures for the AOT core");
            return false;
        }
        int kind = cap_kind(s->type);
        l->cap_name[l->ncap] = names[i];
        l->cap_type[l->ncap] = s->type;
        l->cap_kind[l->ncap] = kind;
        l->cap_slot[l->ncap] = next[kind]++;
        l->ncap++;
    }
    return true;
}
bool aot_lambda_expr(Aot *a, NodeId id, AotType *type) {
    AotLambda *l = aot_find_lambda(a, id);
    if (!l) {
        aot_error(a, a->ast->nodes[id].span, "function value was not collected");
        return false;
    }
    if (!lambda_caps(a, id, l)) return false;
    fprintf(a->out, "(AotFn){ .sig = %u, .fn = (AotFnPtr)%s",
            l->sig, l->cname);
    for (int kind = 0; kind < 3; kind++) {
        uint32_t n = 0;
        for (uint32_t i = 0; i < l->ncap; i++) n += l->cap_kind[i] == kind;
        if (!n) continue;
        fprintf(a->out, ", .%s = { ", cap_array(kind));
        uint32_t slot = 0;
        for (uint32_t i = 0; i < l->ncap; i++) {
            if (l->cap_kind[i] != kind) continue;
            AotSym *s = aot_find(a, l->cap_name[i]);
            while (slot < l->cap_slot[i]) { fputs("0, ", a->out); slot++; }
            fputs(s ? s->cname : "0", a->out);
            if (++slot < n) fputs(", ", a->out);
        }
        fputs(" }", a->out);
    }
    fputs(" }", a->out);
    *type = l->type;
    return true;
}

bool aot_emit_lambdas(Aot *a) {
    for (uint32_t i = 0; i < a->nlambdas; i++) {
        AotLambda *l = &a->lambdas[i];
        AstNode *f = &a->ast->nodes[l->node];
        AotSig *s = &a->sigs[l->sig];
        a->vcounter = 0;
        a->nsyms = 0;
        a->current_ret = s->ret;
        a->ntry = 0;
        a->nloops = 0;
        a->volatile_locals = aot_has_try(a, f->as.func.body);
        fputs("static ", a->out);
        fputs(s->ret == AOT_VOID ? "void" : aot_ctype(a, s->ret), a->out);
        fprintf(a->out, " %s(AotFn *self", l->cname);
        for (uint32_t k = 0; k < f->as.func.params.count; k++) {
            NodeId pid = a->ast->extra[f->as.func.params.start + k];
            AstNode *p = &a->ast->nodes[pid];
            AotSym *sym = aot_declare(a, p->as.param.name, s->pt[k]);
            if (!sym) return false;
            fprintf(a->out, ", %s %s", aot_ctype(a, s->pt[k]), sym->cname);
        }
        fputs(") {\n", a->out);
        if (!l->ncap) fputs("    (void)self;\n", a->out);
        for (uint32_t k = 0; k < l->ncap; k++) {
            AotSym *sym = aot_declare(a, l->cap_name[k], l->cap_type[k]);
            if (!sym) return false;
            snprintf(sym->cname, sizeof(sym->cname), "self->%s[%u]",
                     cap_array(l->cap_kind[k]), l->cap_slot[k]);
            sym->cap_kind = l->cap_kind[k];
            sym->cap_slot = l->cap_slot[k];
        }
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
