#include <stdio.h>

#include "aot.h"

static bool return_default(Aot *a, AotType t) {
    if (t == AOT_VOID) return true;
    if (t == AOT_STRING) fputs("    return NULL;\n", a->out);
    else if (t == AOT_FLOAT) fputs("    return 0.0;\n", a->out);
    else if (t == AOT_BOOL) fputs("    return false;\n", a->out);
    else fputs("    return 0;\n", a->out);
    return true;
}

static bool emit_case(Aot *a, AotIface *in, uint32_t m, AotClass *c,
                      uint32_t ci) {
    AotMethod *cm = aot_find_method(a, c, in->mname[m]);
    if (!cm) {
        aot_error(a, a->ast->nodes[c->node].span,
                  "class does not implement an AOT interface method");
        return false;
    }
    fprintf(a->out, "    case %u: ", ci + 1);
    if (in->mret[m] != AOT_VOID) fputs("return ", a->out);
    fprintf(a->out, "%s(&self->u.c%u", cm->cname, ci);
    for (uint32_t p = 0; p < in->nparams[m]; p++) {
        fprintf(a->out, ", p%u", p);
    }
    fputs(");\n", a->out);
    if (in->mret[m] == AOT_VOID) fputs("        break;\n", a->out);
    return true;
}

bool aot_emit_iface_defs(Aot *a) {
    for (uint32_t i = 0; i < a->nifaces; i++) {
        AotIface *in = &a->ifaces[i];
        for (uint32_t m = 0; m < in->nmethods; m++) {
            fprintf(a->out, "static %s if%um%u(AotIfaceVal *self",
                    aot_ctype(a, in->mret[m]), i, m);
            for (uint32_t p = 0; p < in->nparams[m]; p++) {
                fprintf(a->out, ", %s p%u",
                        aot_ctype(a, in->ptype[m][p]), p);
            }
            fputs(") {\n    switch (self->tag) {\n", a->out);
            for (uint32_t ci = 0; ci < a->nclasses; ci++) {
                AotClass *c = &a->classes[ci];
                if (!aot_class_implements(a, c, in)) continue;
                if (!emit_case(a, in, m, c, ci)) return false;
            }
            fputs("    default: ", a->out);
            if (in->mret[m] == AOT_VOID) fputs("break;\n", a->out);
            else return_default(a, in->mret[m]);
            fputs("    }\n}\n\n", a->out);
        }
    }
    return true;
}

static bool is_local(Aot *a, AstNode *obj) {
    (void)a;
    return obj->kind == N_IDENT;
}

bool aot_iface_method_call(Aot *a, AstNode *call, AotType *type,
                           bool *handled) {
    *handled = false;
    AstNode *callee = &a->ast->nodes[call->as.call.callee];
    if (callee->kind != N_MEMBER) return true;
    bool ok = true;
    AotType ot = aot_infer(a, callee->as.member.object, &ok);
    if (!ok || !aot_is_iface(ot)) return true;
    *handled = true;
    AotIface *in = aot_iface(a, ot);
    int mi = -1;
    for (uint32_t i = 0; i < in->nmethods; i++) {
        if (in->mname[i] == callee->as.member.name) { mi = (int)i; break; }
    }
    if (mi < 0) {
        aot_error(a, call->span, "unknown interface method");
        return false;
    }
    AstNode *obj = &a->ast->nodes[callee->as.member.object];
    if (!is_local(a, obj)) {
        aot_error(a, call->span, "AOT interface calls require a local receiver");
        return false;
    }
    AotSym *s = aot_find(a, obj->as.ident.name);
    if (!s) return false;
    fprintf(a->out, "if%um%d(&%s", (int)(in - a->ifaces), mi, s->cname);
    for (uint32_t i = 0; i < call->as.call.args.count; i++) {
        NodeId aid = a->ast->extra[call->as.call.args.start + i];
        NodeId eid = a->ast->nodes[aid].as.arg.value;
        AotType at;
        fputs(", ", a->out);
        if (i >= in->nparams[mi]) {
            aot_error(a, call->span, "too many interface method arguments");
            return false;
        }
        if (!aot_expr_as(a, eid, in->ptype[mi][i], &at)) return false;
    }
    fputc(')', a->out);
    *type = in->mret[mi];
    return true;
}

bool aot_expr_as(Aot *a, NodeId id, AotType want, AotType *got) {
    bool ok = true;
    AotType have = aot_infer(a, id, &ok);
    if (!ok) return aot_expr(a, id, got);
    if (want == AOT_DYN) {
        if (have == AOT_DYN) return aot_expr(a, id, got);
        const char *box = have == AOT_BOOL ? "aot_box_bool" :
                          have == AOT_FLOAT ? "aot_box_f64" :
                          have == AOT_STRING ? "aot_box_str" :
                          have == AOT_CHAN ? "aot_box_chan" :
                          have == AOT_SHARED ? "aot_box_shared" :
                          have == AOT_INT ? "aot_box_i64" : NULL;
        if (!box) {
            aot_error(a, a->ast->nodes[id].span,
                      "value cannot be boxed into an AotDyn");
            return false;
        }
        fprintf(a->out, "%s(", box);
        if (!aot_expr(a, id, got)) return false;
        fputc(')', a->out);
        *got = AOT_DYN;
        return true;
    }
    if (have == AOT_DYN) {
        const char *unbox = want == AOT_BOOL ? "aot_unbox_bool" :
                            want == AOT_FLOAT ? "aot_unbox_f64" :
                            want == AOT_STRING ? "aot_unbox_str" :
                            want == AOT_CHAN ? "aot_unbox_chan" :
                            want == AOT_SHARED ? "aot_unbox_shared" :
                            want == AOT_INT ? "aot_unbox_i64" : NULL;
        if (!unbox) {
            aot_error(a, a->ast->nodes[id].span,
                      "AotDyn needs a concrete static type here");
            return false;
        }
        fprintf(a->out, "%s(", unbox);
        if (!aot_expr(a, id, got)) return false;
        fputc(')', a->out);
        *got = want;
        return true;
    }
    if (aot_is_map(want)) {
        if (have != want) {
            aot_error(a, a->ast->nodes[id].span,
                      "map type does not match the expected type");
            return false;
        }
        return aot_expr(a, id, got);
    }
    if (aot_is_func(want)) {
        if (!aot_is_func(have)) {
            aot_error(a, a->ast->nodes[id].span,
                      "function value required in this position");
            return false;
        }
        if (have != want) {
            aot_error(a, a->ast->nodes[id].span,
                      "function value signature mismatch");
            return false;
        }
        return aot_expr(a, id, got);
    }
    if (aot_is_iface(want)) {
        if (aot_is_iface(have)) return aot_expr(a, id, got);
        if (!aot_is_class(have)) {
            aot_error(a, a->ast->nodes[id].span,
                      "interface value must come from a class");
            return false;
        }
        AotClass *c = aot_class(a, have);
        AotIface *in = aot_iface(a, want);
        if (!c || !in || !aot_class_implements(a, c, in)) {
            aot_error(a, a->ast->nodes[id].span,
                      "class does not implement this interface");
            return false;
        }
        fprintf(a->out, "((AotIfaceVal){ .tag = %d, .u = { .c%u = ",
                (int)(c - a->classes) + 1, (unsigned)(c - a->classes));
        if (!aot_expr(a, id, got)) return false;
        fputs(" } })", a->out);
        *got = want;
        return true;
    }
    if (aot_is_iface(have)) {
        aot_error(a, a->ast->nodes[id].span,
                  "interface value used where a concrete type is required");
        return false;
    }
    return aot_expr(a, id, got);
}
