#include "verify_internal.h"

static void infer_one_func(V *v, NodeId node, AstNode *fn, StrId cls,
                           Sym *target, bool *changed) {
    if (target && target->has_inferred) {
        return;
    }
    if (!target) {
        Ty old;
        if (ret_infer_get(v, node, &old)) {
            return;
        }
    }

    Scope scope;
    scope_push(v, &scope);

    if (cls != BLOW_NONE) {
        StrId sid = ast_str_add(v->ast, "self", 4);
        Sym *self = declare(v, sid, SYM_VAR, -1, fn->span);
        self->has_inferred = true;
        self->inferred_kind = TY_CLASS;
        self->inferred_name = cls;
    }
    for (uint32_t i = 0; i < fn->as.func.params.count; i++) {
        NodeId pid = v->ast->extra[fn->as.func.params.start + i];
        AstNode *p = &v->ast->nodes[pid];
        Sym *s = declare(v, p->as.param.name, SYM_VAR, -1, p->span);
        s->type = p->as.param.type;
    }

    Ty ret = ty_unknown();
    bool has = false;
    bool conflict = false;
    scan_returns(v, fn, &ret, &has, &conflict);
    scope_pop(v, &scope);

    if (conflict) {
        return;
    }
    Ty t = has ? ret : (Ty){TY_NIL, NULL};
    if (target) {
        infer_store_ty(target, t);
    } else {
        ret_infer_set(v, node, t);
    }
    *changed = true;
}

void infer_func_returns(V *v, NodeId program) {
    AstNode *prog = &v->ast->nodes[program];
    bool saved = v->quiet;
    v->quiet = true;

    for (int pass = 0; pass < 8; pass++) {
        bool changed = false;
        for (uint32_t i = 0; i < prog->as.program.decls.count; i++) {
            NodeId id = v->ast->extra[prog->as.program.decls.start + i];
            AstNode *n = &v->ast->nodes[id];
            if (n->kind != N_FUNC || n->as.func.has_ret) {
                continue;
            }
            Sym *sym = scope_find_local(v->scope, n->as.func.name);
            infer_one_func(v, id, n, BLOW_NONE, sym, &changed);
        }

        for (uint32_t i = 0; i < prog->as.program.decls.count; i++) {
            NodeId id = v->ast->extra[prog->as.program.decls.start + i];
            AstNode *cls = &v->ast->nodes[id];
            if (cls->kind != N_CLASS) {
                continue;
            }
            for (uint32_t k = 0; k < cls->as.class_.methods.count; k++) {
                NodeId mid =
                    v->ast->extra[cls->as.class_.methods.start + k];
                AstNode *m = &v->ast->nodes[mid];
                if (!m->as.func.has_ret) {
                    infer_one_func(v, mid, m, cls->as.class_.name, NULL,
                                   &changed);
                }
            }
        }

        if (!changed) {
            break;
        }
    }

    v->quiet = saved;
}
