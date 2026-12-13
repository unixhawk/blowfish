#include "token.h"
#include "verify_internal.h"

static Ty infer_ident(V *v, AstNode *n) {
    Sym *s = scope_find(v->scope, n->as.ident.name);
    if (!s) {
        return ty_unknown();
    }
    if (s->type != BLOW_NONE) {
        return ty_from_type(v, s->type);
    }
    if (s->has_inferred) {
        Ty t = {s->inferred_kind, NULL};
        if ((s->inferred_kind == TY_CLASS || s->inferred_kind == TY_ENUM ||
             s->inferred_kind == TY_INTERFACE) &&
            s->inferred_name != BLOW_NONE) {
            t.sym = scope_find(v->scope, s->inferred_name);
        }
        return t;
    }
    if (s->kind == SYM_CLASS) {
        return (Ty){TY_CLASS, s};
    }
    if (s->kind == SYM_ENUM) {
        return (Ty){TY_ENUM, s};
    }
    if (s->kind == SYM_INTERFACE) {
        return (Ty){TY_INTERFACE, s};
    }
    return ty_unknown();
}

void infer_store_ty(Sym *s, Ty t) {
    if (t.kind == TY_UNKNOWN) {
        s->has_inferred = false;
        s->inferred_kind = TY_UNKNOWN;
        s->inferred_name = BLOW_NONE;
        return;
    }
    s->has_inferred = true;
    s->inferred_kind = t.kind;
    s->inferred_name =
        ((t.kind == TY_CLASS || t.kind == TY_ENUM ||
          t.kind == TY_INTERFACE) &&
         t.sym)
            ? t.sym->name
            : BLOW_NONE;
}

void infer_store(V *v, Sym *s, NodeId expr) {
    infer_store_ty(s, infer_expr(v, expr));
}

static Ty infer_member(V *v, AstNode *n) {
    AstNode *obj = &v->ast->nodes[n->as.member.object];
    if (obj->kind == N_IDENT) {
        Sym *s = scope_find(v->scope, obj->as.ident.name);
        if (s && s->kind == SYM_ENUM) {
            return (Ty){TY_ENUM, s};
        }
    }
    Ty t = infer_expr(v, n->as.member.object);
    if (t.kind == TY_CLASS && t.sym) {
        return class_field_type(v, t.sym, n->as.member.name);
    }
    return ty_unknown();
}

static Ty infer_call(V *v, AstNode *n) {
    AstNode *c = &v->ast->nodes[n->as.call.callee];
    if (c->kind == N_IDENT) {
        Sym *s = scope_find(v->scope, c->as.ident.name);
        if (!s) {
            return ty_unknown();
        }
        if (s->kind == SYM_CLASS) {
            return (Ty){TY_CLASS, s};
        }
        if (s->type != BLOW_NONE) {
            return ty_from_type(v, s->type);
        }
        if (s->has_inferred) {
            Ty t = {s->inferred_kind, NULL};
            if ((s->inferred_kind == TY_CLASS ||
                 s->inferred_kind == TY_ENUM ||
                 s->inferred_kind == TY_INTERFACE) &&
                s->inferred_name != BLOW_NONE) {
                t.sym = scope_find(v->scope, s->inferred_name);
            }
            return t;
        }
        return ty_unknown();
    }
    if (c->kind == N_MEMBER) {
        AstNode *obj = &v->ast->nodes[c->as.member.object];
        if (obj->kind == N_IDENT) {
            Sym *s = scope_find(v->scope, obj->as.ident.name);
            if (s && s->kind == SYM_ENUM) {
                return (Ty){TY_ENUM, s};
            }
        }
        Ty t = infer_expr(v, c->as.member.object);
        if ((t.kind == TY_CLASS || t.kind == TY_INTERFACE) && t.sym) {
            return owner_method_ret(v, t.sym, c->as.member.name);
        }
    }
    return ty_unknown();
}

Ty infer_expr(V *v, NodeId id) {
    Ty u = ty_unknown();
    if (id == BLOW_NONE || id >= v->ast->node_count) {
        return u;
    }
    AstNode *n = &v->ast->nodes[id];

    switch (n->kind) {
    case N_INT: return (Ty){TY_INT, NULL};
    case N_FLOAT: return (Ty){TY_FLOAT, NULL};
    case N_STRING: return (Ty){TY_STRING, NULL};
    case N_BOOL: return (Ty){TY_BOOL, NULL};
    case N_NIL: return (Ty){TY_NIL, NULL};
    case N_LIST: return (Ty){TY_LIST, NULL};
    case N_MAP: return (Ty){TY_MAP, NULL};
    case N_RANGE: return (Ty){TY_RANGE, NULL};
    case N_IDENT: return infer_ident(v, n);
    case N_MEMBER: return infer_member(v, n);
    case N_CALL: return infer_call(v, n);
    case N_UNARY: {
        Ty t = infer_expr(v, n->as.unary.operand);
        if ((TokenKind)n->as.unary.op == TK_BANG) {
            return (Ty){TY_BOOL, NULL};
        }
        return t;
    }
    case N_BINARY: {
        TokenKind op = (TokenKind)n->as.binary.op;
        Ty a = infer_expr(v, n->as.binary.lhs);
        Ty b = infer_expr(v, n->as.binary.rhs);

        if (op == TK_EQ_EQ || op == TK_BANG_EQ || op == TK_LT ||
            op == TK_LE || op == TK_GT || op == TK_GE || op == TK_AND_AND ||
            op == TK_OR_OR) {
            return (Ty){TY_BOOL, NULL};
        }
        if (op == TK_PLUS && a.kind == TY_STRING && b.kind == TY_STRING) {
            return (Ty){TY_STRING, NULL};
        }
        if (a.kind == TY_FLOAT || b.kind == TY_FLOAT) {
            return (Ty){TY_FLOAT, NULL};
        }
        if (a.kind == TY_INT || b.kind == TY_INT) {
            return (Ty){TY_INT, NULL};
        }
        return u;
    }
    case N_CAST:
        return ty_from_type(v, n->as.cast.type);
    default:
        return u;
    }
}

void check_var_decl(V *v, AstNode *n) {
    if (n->as.var.has_type) {
        check_type(v, n->as.var.type);
        Ty want = ty_from_type(v, n->as.var.type);
        Ty got = infer_expr(v, n->as.var.init);
        if (!ty_assignable(v, want, got)) {
            char wb[64], gb[64];
            ty_display(v, want, wb, sizeof(wb));
            ty_display(v, got, gb, sizeof(gb));
            diag(v, "E0203", n->span,
                 "type mismatch: expected `%s`, got `%s`", wb, gb);
        }
    }
    check_expr(v, n->as.var.init);
    Sym *sym = scope_find(v->scope, n->as.var.name);
    if (!sym) {
        return;
    }
    if (n->as.var.has_type) {
        sym->type = n->as.var.type;
    } else {
        infer_store(v, sym, n->as.var.init);
    }
    sym->is_mutable = n->kind == N_VAR;
}
