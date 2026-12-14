#include <stdio.h>
#include <string.h>

#include "aot.h"

AotIface *aot_find_iface(Aot *a, StrId name) {
    for (uint32_t i = 0; i < a->nifaces; i++) {
        if (a->ifaces[i].name == name) return &a->ifaces[i];
    }
    return NULL;
}

AotIface *aot_iface(Aot *a, AotType t) {
    int i = (int)t - AOT_IFACE_BASE;
    return (i >= 0 && (uint32_t)i < a->nifaces) ? &a->ifaces[i] : NULL;
}

AotType aot_iface_type(Aot *a, AotIface *i) {
    return (AotType)(AOT_IFACE_BASE + (int)(i - a->ifaces));
}

static AotType sig_type(Aot *a, TypeId t, bool allow_void) {
    AotType at = aot_type(a, t);
    if (allow_void && at == AOT_VOID) return at;
    if (at == AOT_INT || at == AOT_BOOL || at == AOT_FLOAT ||
        at == AOT_STRING) {
        return at;
    }
    return AOT_BAD;
}

bool aot_collect_ifaces(Aot *a, NodeId program) {
    AstNode *prog = &a->ast->nodes[program];
    for (uint32_t d = 0; d < prog->as.program.decls.count; d++) {
        NodeId id = a->ast->extra[prog->as.program.decls.start + d];
        AstNode *n = &a->ast->nodes[id];
        if (n->kind != N_INTERFACE) continue;
        if (a->nifaces == 16 ||
            n->as.interface_.methods.count > AOT_MAX_METHOD) {
            aot_error(a, n->span, "interface is too large for the AOT core");
            return false;
        }
        AotIface *i = &a->ifaces[a->nifaces];
        memset(i, 0, sizeof(*i));
        i->name = n->as.interface_.name;
        for (uint32_t m = 0; m < n->as.interface_.methods.count; m++) {
            NodeId mid = a->ast->extra[n->as.interface_.methods.start + m];
            AstNode *ms = &a->ast->nodes[mid];
            if (ms->as.method_sig.params.count > AOT_MAX_PARAM) {
                aot_error(a, ms->span, "interface method has too many params");
                return false;
            }
            i->mname[i->nmethods] = ms->as.method_sig.name;
            i->mret[i->nmethods] = ms->as.method_sig.has_ret
                ? sig_type(a, ms->as.method_sig.ret, false) : AOT_VOID;
            i->nparams[i->nmethods] = ms->as.method_sig.params.count;
            for (uint32_t p = 0; p < ms->as.method_sig.params.count; p++) {
                NodeId pid = a->ast->extra[ms->as.method_sig.params.start + p];
                AstNode *par = &a->ast->nodes[pid];
                AotType pt = sig_type(a, par->as.param.type, false);
                if (pt == AOT_BAD || i->mret[i->nmethods] == AOT_BAD) {
                    aot_error(a, par->span,
                              "AOT interface types must be primitive or string");
                    return false;
                }
                i->ptype[i->nmethods][p] = pt;
            }
            if (i->mret[i->nmethods] == AOT_BAD) {
                aot_error(a, ms->span,
                          "AOT interface return must be primitive or string");
                return false;
            }
            i->nmethods++;
        }
        a->nifaces++;
    }

    for (uint32_t ci = 0; ci < a->nclasses; ci++) {
        AotClass *c = &a->classes[ci];
        AstNode *cls = &a->ast->nodes[c->node];
        if (cls->as.class_.interfaces.count > 8) {
            aot_error(a, cls->span, "class implements too many interfaces");
            return false;
        }
        for (uint32_t k = 0; k < cls->as.class_.interfaces.count; k++) {
            StrId name = a->ast->extra[cls->as.class_.interfaces.start + k];
            if (!aot_find_iface(a, name)) {
                aot_error(a, cls->span, "unknown interface for AOT class");
                return false;
            }
            c->ifaces[c->nifaces++] = name;
        }
    }
    return true;
}

bool aot_class_implements(Aot *a, AotClass *c, AotIface *i) {
    (void)a;
    for (uint32_t k = 0; k < c->nifaces; k++) {
        if (c->ifaces[k] == i->name) return true;
    }
    return false;
}

void aot_emit_iface_structs(Aot *a) {
    if (!a->nclasses) {
        fputs("typedef struct { int64_t tag; } AotIfaceVal;\n\n", a->out);
        return;
    }
    fputs("typedef struct { int64_t tag; union { ", a->out);
    for (uint32_t i = 0; i < a->nclasses; i++) {
        AotClass *c = &a->classes[i];
        fprintf(a->out, "%s c%u; ", c->cname, i);
    }
    fputs("} u; } AotIfaceVal;\n\n", a->out);
}

void aot_emit_iface_protos(Aot *a) {
    for (uint32_t i = 0; i < a->nifaces; i++) {
        AotIface *in = &a->ifaces[i];
        for (uint32_t m = 0; m < in->nmethods; m++) {
            fprintf(a->out, "static %s if%um%u(AotIfaceVal *self",
                    aot_ctype(a, in->mret[m]), i, m);
            for (uint32_t p = 0; p < in->nparams[m]; p++) {
                fprintf(a->out, ", %s", aot_ctype(a, in->ptype[m][p]));
            }
            fputs(");\n", a->out);
        }
    }
}
