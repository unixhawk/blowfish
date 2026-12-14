#include <stdio.h>

#include "aot.h"

/* Capture layout, creation and binding for lambda bodies. */

enum {
    CAP_INT = 0,
    CAP_FLOAT = 1,
    CAP_STRING = 2,
    CAP_PTR = 3,
    CAP_FUNC = 4,
    CAP_KINDS = 5
};

static int cap_kind(AotType t) {
    if (t == AOT_INT || t == AOT_BOOL) return CAP_INT;
    if (t == AOT_FLOAT) return CAP_FLOAT;
    if (t == AOT_STRING) return CAP_STRING;
    if (aot_is_list(t) || aot_is_map(t) || aot_is_class(t) ||
        aot_is_iface(t)) {
        return CAP_PTR;
    }
    if (aot_is_func(t)) return CAP_FUNC;
    return -1;
}

static const char *cap_array(int kind) {
    switch (kind) {
    case CAP_INT: return "ci";
    case CAP_FLOAT: return "cf";
    case CAP_STRING: return "cs";
    case CAP_PTR: return "cp";
    default: return "af";
    }
}

/* Resolves the free names of the lambda against the enclosing scope and
 * records the capture layout on the lambda. */
static bool lambda_prepare(Aot *a, NodeId id, AotLambda *l) {
    AstNode *f = &a->ast->nodes[id];
    StrId names[AOT_CAP_USE];
    uint32_t nn = 0;
    if (!aot_capture_names(a, f, names, &nn)) return false;
    uint32_t next[CAP_KINDS] = {0, 0, 0, 0, 0};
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
        int kind = cap_kind(s->type);
        if (kind < 0) {
            aot_error(a, f->span,
                      "AOT function values capture only scalars, strings, "
                      "lists, maps, classes, interfaces and functions");
            return false;
        }
        if (l->ncap == AOT_MAX_CAP) {
            aot_error(a, f->span, "too many captures for the AOT core");
            return false;
        }
        l->cap_name[l->ncap] = names[i];
        l->cap_type[l->ncap] = s->type;
        l->cap_kind[l->ncap] = kind;
        l->cap_slot[l->ncap] = next[kind]++;
        l->ncap++;
    }
    return true;
}

bool aot_lambda_bind_caps(Aot *a, AotLambda *l) {
    for (uint32_t k = 0; k < l->ncap; k++) {
        AotType t = l->cap_type[k];
        int kind = l->cap_kind[k];
        AotSym *sym = aot_declare(a, l->cap_name[k], t);
        if (!sym) return false;
        if (kind == CAP_PTR && (aot_is_class(t) || aot_is_iface(t))) {
            snprintf(sym->cname, sizeof(sym->cname),
                     "(*(%s *)self->cp[%u])", aot_ctype(a, t),
                     l->cap_slot[k]);
        } else if (kind == CAP_PTR) {
            snprintf(sym->cname, sizeof(sym->cname), "((%s)self->cp[%u])",
                     aot_ctype(a, t), l->cap_slot[k]);
        } else if (kind == CAP_FUNC) {
            snprintf(sym->cname, sizeof(sym->cname), "(*self->af[%u])",
                     l->cap_slot[k]);
        } else {
            snprintf(sym->cname, sizeof(sym->cname), "self->%s[%u]",
                     cap_array(kind), l->cap_slot[k]);
        }
        sym->cap_kind = kind;
        sym->cap_slot = l->cap_slot[k];
    }
    return true;
}

static bool emit_cap_value(Aot *a, AotLambda *l, uint32_t i) {
    AotSym *s = aot_find(a, l->cap_name[i]);
    if (!s) {
        fputs("0", a->out);
        return true;
    }
    AotType t = l->cap_type[i];
    int kind = l->cap_kind[i];
    bool boxed = kind == CAP_FUNC ||
                 (kind == CAP_PTR && (aot_is_class(t) || aot_is_iface(t)));
    if (!boxed) {
        fputs(s->cname, a->out);
        return true;
    }
    /* Value copy into the arena so captures outlive the enclosing frame. */
    fputs("aot_fn_box(&(", a->out);
    if (kind == CAP_PTR && aot_is_class(t) && s->is_ptr) {
        fputc('*', a->out);
    }
    fprintf(a->out, "%s), sizeof(%s))", s->cname, aot_ctype(a, t));
    return true;
}

bool aot_lambda_expr(Aot *a, NodeId id, AotType *type) {
    AotLambda *l = aot_find_lambda(a, id);
    if (!l) {
        aot_error(a, a->ast->nodes[id].span, "function value was not collected");
        return false;
    }
    if (!lambda_prepare(a, id, l)) return false;
    fprintf(a->out, "(AotFn){ .sig = %u, .fn = (AotFnPtr)%s",
            l->sig, l->cname);
    for (int kind = 0; kind < CAP_KINDS; kind++) {
        uint32_t n = 0;
        for (uint32_t i = 0; i < l->ncap; i++) n += l->cap_kind[i] == kind;
        if (!n) continue;
        fprintf(a->out, ", .%s = { ", cap_array(kind));
        uint32_t slot = 0;
        for (uint32_t i = 0; i < l->ncap; i++) {
            if (l->cap_kind[i] != kind) continue;
            while (slot < l->cap_slot[i]) {
                fputs("0, ", a->out);
                slot++;
            }
            if (!emit_cap_value(a, l, i)) return false;
            if (++slot < n) fputs(", ", a->out);
        }
        fputs(" }", a->out);
    }
    fputs(" }", a->out);
    *type = l->type;
    return true;
}
