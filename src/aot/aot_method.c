#include <stdio.h>
#include <string.h>

#include "aot.h"

bool aot_collect_methods(Aot *a) {
    for (uint32_t ci = 0; ci < a->nclasses; ci++) {
        AotClass *c = &a->classes[ci];
        AstNode *cls = &a->ast->nodes[c->node];
        for (uint32_t i = 0; i < cls->as.class_.methods.count; i++) {
            NodeId mid = a->ast->extra[cls->as.class_.methods.start + i];
            AstNode *m = &a->ast->nodes[mid];
            if (a->nmethods == 64) {
                aot_error(a, m->span, "too many methods for the AOT core");
                return false;
            }
            if (m->as.func.params.count > 8) {
                aot_error(a, m->span, "too many method parameters");
                return false;
            }
            a->methods[a->nmethods].cls = (int)ci;
            a->methods[a->nmethods].node = mid;
            snprintf(a->methods[a->nmethods].cname, 12, "m%u", a->nmethods);
            a->methods[a->nmethods].ret =
                m->as.func.has_ret ? aot_type(a, m->as.func.ret) : AOT_VOID;
            a->nmethods++;
        }
    }
    return true;
}

static void method_args(Aot *a, AotMethod *m, bool defs) {
    AstNode *f = &a->ast->nodes[m->node];
    AotClass *c = &a->classes[m->cls];
    fprintf(a->out, "%s *self", c->cname);
    for (uint32_t i = 0; i < f->as.func.params.count; i++) {
        NodeId pid = a->ast->extra[f->as.func.params.start + i];
        AstNode *p = &a->ast->nodes[pid];
        AotType t = aot_type(a, p->as.param.type);
        if (defs) {
            AotSym *s = aot_declare(a, p->as.param.name, t);
            fprintf(a->out, ", %s %s", aot_ctype(a, t), s->cname);
        } else {
            fprintf(a->out, ", %s", aot_ctype(a, t));
        }
    }
}

void aot_emit_method_protos(Aot *a) {
    for (uint32_t i = 0; i < a->nmethods; i++) {
        AotMethod *m = &a->methods[i];
        fprintf(a->out, "static %s %s(", aot_ctype(a, m->ret), m->cname);
        method_args(a, m, false);
        fprintf(a->out, ");\n");
    }
}

static bool emit_method(Aot *a, AotMethod *m) {
    AstNode *f = &a->ast->nodes[m->node];
    a->vcounter = 0;
    a->nsyms = 0;
    a->current_ret = m->ret;
    a->ntry = 0; a->nloops = 0;
    a->volatile_locals = aot_has_try(a, f->as.func.body);
    if (!f->as.func.expr_body) aot_plan_strbufs(a, f->as.func.body);
    StrId self = ast_str_add(a->ast, "self", 4);
    AotSym *ss = aot_declare(a, self, (AotType)(AOT_CLASS_BASE + m->cls));
    if (!ss) return false;
    snprintf(ss->cname, sizeof(ss->cname), "self");
    ss->is_ptr = true;
    fprintf(a->out, "static %s %s(", aot_ctype(a, m->ret), m->cname);
    method_args(a, m, true);
    fputs(") {\n    (void)self;\n", a->out);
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
    return ok;
}

bool aot_emit_methods(Aot *a) {
    for (uint32_t i = 0; i < a->nmethods; i++) {
        if (!emit_method(a, &a->methods[i])) return false;
    }
    return true;
}

AotMethod *aot_find_method(Aot *a, AotClass *c, StrId name) {
    for (uint32_t i = 0; i < a->nmethods; i++) {
        AotMethod *m = &a->methods[i];
        AstNode *f = &a->ast->nodes[m->node];
        if (m->cls == (int)(c - a->classes) && f->as.func.name == name) {
            return m;
        }
    }
    return NULL;
}

bool aot_class_method_call(Aot *a, AstNode *call, AotType *type,
                           bool *handled) {
    *handled = false;
    AstNode *callee = &a->ast->nodes[call->as.call.callee];
    if (callee->kind != N_MEMBER) return true;
    bool ok = true;
    AotType ot = aot_infer(a, callee->as.member.object, &ok);
    if (!ok || !aot_is_class(ot)) return true;
    *handled = true;
    AotClass *c = aot_class(a, ot);
    AotMethod *m = aot_find_method(a, c, callee->as.member.name);
    if (!m) {
        aot_error(a, call->span, "unknown class method");
        return false;
    }
    AstNode *obj = &a->ast->nodes[callee->as.member.object];
    if (obj->kind != N_IDENT) {
        aot_error(a, call->span, "AOT method calls require a local receiver");
        return false;
    }
    AotSym *s = aot_find(a, obj->as.ident.name);
    if (!s) return false;
    fprintf(a->out, "%s(", m->cname);
    if (s->is_ptr) fputs(s->cname, a->out);
    else fprintf(a->out, "&%s", s->cname);
    if (call->as.call.args.count) fputs(", ", a->out);
    AstNode *fm = &a->ast->nodes[m->node];
    for (uint32_t i = 0; i < call->as.call.args.count; i++) {
        NodeId aid = a->ast->extra[call->as.call.args.start + i];
        NodeId eid = a->ast->nodes[aid].as.arg.value;
        AotType at;
        AotType want = AOT_BAD;
        if (i < fm->as.func.params.count) {
            NodeId pid = a->ast->extra[fm->as.func.params.start + i];
            want = aot_type(a, a->ast->nodes[pid].as.param.type);
        }
        if (i) fputs(", ", a->out);
        if (want != AOT_BAD) {
            if (!aot_expr_as(a, eid, want, &at)) return false;
        } else if (!aot_expr(a, eid, &at)) return false;
    }
    fputc(')', a->out);
    *type = m->ret;
    return true;
}
