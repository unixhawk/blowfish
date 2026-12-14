#include <string.h>

#include "verify_internal.h"

void check_func_body(V *v, AstNode *n) {
    Scope scope;
    scope_push(v, &scope);
    if (v->current_class != BLOW_NONE) {
        StrId self_id = ast_str_add(v->ast, "self", 4);
        Sym *self = declare(v, self_id, SYM_VAR, -1, n->span);
        self->is_mutable = true;
        self->has_inferred = true;
        self->inferred_kind = TY_CLASS;
        self->inferred_name = v->current_class;
    }

    for (uint32_t i = 0; i < n->as.func.params.count; i++) {
        NodeId pid = v->ast->extra[n->as.func.params.start + i];
        AstNode *p = &v->ast->nodes[pid];
        check_type(v, p->as.param.type);
        Sym *sym = declare(v, p->as.param.name, SYM_VAR, -1, p->span);
        sym->type = p->as.param.type;
    }

    if (n->as.func.has_ret) {
        check_type(v, n->as.func.ret);
    }

    TypeId saved_ret = v->current_ret;
    v->current_ret = n->as.func.has_ret ? n->as.func.ret : BLOW_NONE;

    if (n->as.func.expr_body) {
        check_expr(v, n->as.func.body_expr);
    } else {
        AstNode *b = &v->ast->nodes[n->as.func.body];
        for (uint32_t i = 0; i < b->as.block.stmts.count; i++) {
            check_stmt(v, v->ast->extra[b->as.block.stmts.start + i]);
        }
    }

    check_func_exit(v, n);
    v->current_ret = saved_ret;
    scope_pop(v, &scope);
}

void check_decl_body(V *v, NodeId id) {
    AstNode *n = &v->ast->nodes[id];

    switch (n->kind) {
    case N_VAL:
    case N_VAR:
    case N_CONST:
        check_var_decl(v, n);
        break;
    case N_FUNC:
        check_func_body(v, n);
        break;
    case N_CLASS: {
        check_class_unique(v, n);
        check_class_interfaces(v, n);
        for (uint32_t i = 0; i < n->as.class_.fields.count; i++) {
            NodeId fid = v->ast->extra[n->as.class_.fields.start + i];
            check_type(v, v->ast->nodes[fid].as.field.type);
        }
        StrId saved_class = v->current_class;
        v->current_class = n->as.class_.name;
        for (uint32_t i = 0; i < n->as.class_.methods.count; i++) {
            check_decl_body(v, v->ast->extra[n->as.class_.methods.start + i]);
        }
        v->current_class = saved_class;
        break;
    }
    case N_ENUM:
        check_enum_unique(v, n);
        for (uint32_t i = 0; i < n->as.enum_.variants.count; i++) {
            NodeId vid = v->ast->extra[n->as.enum_.variants.start + i];
            AstNode *var = &v->ast->nodes[vid];
            for (uint32_t k = 0; k < var->as.variant.payload.count; k++) {
                check_type(v, (TypeId)v->ast
                                  ->extra[var->as.variant.payload.start + k]);
            }
        }
        break;
    case N_INTERFACE:
        for (uint32_t i = 0; i < n->as.interface_.methods.count; i++) {
            NodeId mid = v->ast->extra[n->as.interface_.methods.start + i];
            AstNode *m = &v->ast->nodes[mid];
            for (uint32_t k = 0; k < m->as.method_sig.params.count; k++) {
                NodeId pid =
                    v->ast->extra[m->as.method_sig.params.start + k];
                check_type(v, v->ast->nodes[pid].as.param.type);
            }
            if (m->as.method_sig.has_ret) {
                check_type(v, m->as.method_sig.ret);
            }
        }
        break;
    case N_EXTERN:
        for (uint32_t i = 0; i < n->as.extern_.params.count; i++) {
            NodeId pid = v->ast->extra[n->as.extern_.params.start + i];
            check_type(v, v->ast->nodes[pid].as.param.type);
        }
        if (n->as.extern_.has_ret) {
            check_type(v, n->as.extern_.ret);
        }
        break;
    default:
        break;
    }
}

void declare_top(V *v, NodeId id) {
    AstNode *n = &v->ast->nodes[id];
    switch (n->kind) {
    case N_VAL:
    case N_VAR: {
        Sym *sym = declare(v, n->as.var.name, SYM_VAR, -1, n->span);
        if (n->as.var.has_type) {
            sym->type = n->as.var.type;
        }
        sym->is_mutable = n->kind == N_VAR;
        break;
    }
    case N_CONST: {
        Sym *sym = declare(v, n->as.var.name, SYM_CONST, -1, n->span);
        if (n->as.var.has_type) {
            sym->type = n->as.var.type;
        }
        break;
    }
    case N_FUNC: {
        Sym *sym = declare(v, n->as.func.name, SYM_FUNC,
                           (int)n->as.func.params.count, n->span);
        sym->node = id;
        if (n->as.func.has_ret) {
            sym->type = n->as.func.ret;
        }
        break;
    }
    case N_CLASS: {
        Sym *sym = declare(v, n->as.class_.name, SYM_CLASS, -1, n->span);
        sym->node = id;
        break;
    }
    case N_ENUM: {
        Sym *sym = declare(v, n->as.enum_.name, SYM_ENUM, -1, n->span);
        sym->node = id;
        break;
    }
    case N_INTERFACE: {
        Sym *sym =
            declare(v, n->as.interface_.name, SYM_INTERFACE, -1, n->span);
        sym->node = id;
        break;
    }
    case N_EXTERN: {
        Sym *sym = declare(v, n->as.extern_.name, SYM_EXTERN,
                           (int)n->as.extern_.params.count, n->span);
        sym->node = id;
        if (n->as.extern_.has_ret) {
            sym->type = n->as.extern_.ret;
        }
        break;
    }
    default:
        break;
    }
}

static void declare_builtin(V *v, const char *name, SymKind kind, int arity) {
    StrId id = ast_str_add(v->ast, name, (uint32_t)strlen(name));
    BlowfishSpan span;
    memset(&span, 0, sizeof(span));
    declare(v, id, kind, arity, span);
}

void declare_builtins(V *v) {
    declare_builtin(v, "print", SYM_FUNC, -1);
    declare_builtin(v, "str", SYM_FUNC, 1);
    declare_builtin(v, "len", SYM_FUNC, 1);
    declare_builtin(v, "grant", SYM_FUNC, 1);
    declare_builtin(v, "yield", SYM_FUNC, 0);
    declare_builtin(v, "channel", SYM_FUNC, -1);
    declare_builtin(v, "select", SYM_FUNC, -1);
    declare_builtin(v, "size_of", SYM_FUNC, 1);
    declare_builtin(v, "align_of", SYM_FUNC, 1);
    declare_builtin(v, "offset_of", SYM_FUNC, 2);
    declare_builtin(v, "relaxed", SYM_VAR, -1);
    declare_builtin(v, "acquire", SYM_VAR, -1);
    declare_builtin(v, "release", SYM_VAR, -1);
    declare_builtin(v, "acqrel", SYM_VAR, -1);
    declare_builtin(v, "seqcst", SYM_VAR, -1);
    declare_builtin(v, "Shared", SYM_FUNC, -1);
    declare_builtin(v, "atom", SYM_FUNC, -1);
    /* Error/list/write are not implemented by the bytecode backend;
     * leaving them undeclared makes `check` reject them instead of passing
     * check and failing later in `build`. */
}


