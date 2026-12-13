#include <stdio.h>
#include "token.h"
#include "verify_internal.h"

static void check_args(V *v, IdRange args) {
    for (uint32_t i = 0; i < args.count; i++) {
        AstNode *arg = &v->ast->nodes[v->ast->extra[args.start + i]];
        check_expr(v, arg->as.arg.value);
    }
}

static void check_call_arg_types(V *v, AstNode *call, Sym *sym) {
    if (sym->node == BLOW_NONE || sym->node >= v->ast->node_count) {
        return;
    }
    AstNode *fn = &v->ast->nodes[sym->node];
    IdRange params;

    if (fn->kind == N_FUNC) {
        params = fn->as.func.params;
    } else if (fn->kind == N_EXTERN) {
        params = fn->as.extern_.params;
    } else {
        return;
    }

    uint32_t n = call->as.call.args.count;
    for (uint32_t i = 0; i < n && i < params.count; i++) {
        NodeId pid = v->ast->extra[params.start + i];
        NodeId aid = v->ast->extra[call->as.call.args.start + i];
        AstNode *p = &v->ast->nodes[pid];
        AstNode *arg = &v->ast->nodes[aid];

        Ty want = ty_from_type(v, p->as.param.type);
        Ty got = infer_expr(v, arg->as.arg.value);
        if (!ty_assignable(v, want, got)) {
            char wb[64], gb[64];
            ty_display(v, want, wb, sizeof(wb));
            ty_display(v, got, gb, sizeof(gb));
            diag(v, "E0203", v->ast->nodes[arg->as.arg.value].span,
                 "argument %u: expected `%s`, got `%s`", i + 1, wb, gb);
        }
    }
}

void check_expr(V *v, NodeId id) {
    if (id == BLOW_NONE || id >= v->ast->node_count) {
        return;
    }
    AstNode *n = &v->ast->nodes[id];

    switch (n->kind) {
    case N_FUNC:
        check_func_body(v, n);
        break;
    case N_IDENT: {
        Sym *s = scope_find(v->scope, n->as.ident.name);
        char nb[64];
        name_at(v->ast, n->as.ident.name, nb, sizeof(nb));
        if (!s) {
            diag(v, "E0201", n->span, "undefined name `%s`", nb);
        } else if (s->kind == SYM_EXTERN) {
            diag(v, "E0216", n->span,
                 "extern function `%s` cannot be used as a value", nb);
        }
        break;
    }
    case N_CALL: {
        NodeId callee = n->as.call.callee;
        AstNode *c = &v->ast->nodes[callee];
        if (c->kind == N_IDENT) {
            Sym *sym = scope_find(v->scope, c->as.ident.name);
            char nb[64];
            name_at(v->ast, c->as.ident.name, nb, sizeof(nb));
            if (!sym) {
                diag(v, "E0202", c->span, "undefined function `%s`", nb);
            } else if (sym->kind == SYM_FUNC || sym->kind == SYM_EXTERN) {
                int given = (int)n->as.call.args.count;
                if (sym->arity >= 0 && given != sym->arity) {
                    diag(v, "E0204", c->span,
                         "`%s` expects %d argument(s), got %d", nb, sym->arity,
                         given);
                }
                check_call_arg_types(v, n, sym);
            } else if (sym->kind == SYM_CLASS) {
                check_class_args(v, n, sym);
            } else if (sym->kind != SYM_VAR && sym->kind != SYM_CONST) {
                diag(v, "E0216", c->span, "`%s` is not callable", nb);
            }
        } else if (c->kind == N_MEMBER) {
            check_expr(v, c->as.member.object);
            check_member_call(v, n, c);
        } else {
            check_expr(v, callee);
        }
        check_args(v, n->as.call.args);
        break;
    }
    case N_MEMBER:
        check_expr(v, n->as.member.object);
        check_member_field(v, n);
        break;
    case N_INDEX:
        check_expr(v, n->as.index.object);
        check_expr(v, n->as.index.index);
        break;
    case N_UNARY: {
        TokenKind op = (TokenKind)n->as.unary.op;
        if ((op == TK_KW_SPAWN || op == TK_KW_THREAD) &&
            n->as.unary.operand != BLOW_NONE &&
            n->as.unary.operand < v->ast->node_count) {
            AstNode *call = &v->ast->nodes[n->as.unary.operand];
            if (call->kind == N_CALL) {
                AstNode *cal = &v->ast->nodes[call->as.call.callee];
                Sym *s = cal->kind == N_IDENT
                             ? scope_find(v->scope, cal->as.ident.name)
                             : NULL;
                if (s && s->kind == SYM_EXTERN) {
                    char nb[64];
                    name_at(v->ast, cal->as.ident.name, nb, sizeof(nb));
                    diag(v, "E0216", cal->span,
                         "extern function `%s` cannot be used as a task", nb);
                }
            }
        }
        check_expr(v, n->as.unary.operand);
        break;
    }
    case N_BINARY: {
        TokenKind op = (TokenKind)n->as.binary.op;
        check_expr(v, n->as.binary.lhs);
        check_expr(v, n->as.binary.rhs);
        if (op == TK_AND_AND) {
            check_condition(v, n->as.binary.lhs, "&&");
            check_condition(v, n->as.binary.rhs, "&&");
        } else if (op == TK_OR_OR) {
            check_condition(v, n->as.binary.lhs, "||");
            check_condition(v, n->as.binary.rhs, "||");
        }
        break;
    }
    case N_CAST: {
        check_expr(v, n->as.cast.value);
        check_type(v, n->as.cast.type);
        Ty from = infer_expr(v, n->as.cast.value);
        AstNode *t = n->as.cast.type == BLOW_NONE ? NULL
                         : &v->ast->nodes[n->as.cast.type];
        StrId tn = t && t->kind == N_TYPE_BASE ? t->as.type.name : BLOW_NONE;
        bool numeric = tn != BLOW_NONE &&
                       (is_int_name(v->ast, tn) ||
                        str_is_c(v->ast, tn, "f32") ||
                        str_is_c(v->ast, tn, "f64"));
        bool bad_from = from.kind != TY_UNKNOWN && from.kind != TY_INT &&
                        from.kind != TY_FLOAT;
        if (!numeric || bad_from) {
            char fb[64], tb[64];
            ty_display(v, from, fb, sizeof(fb));
            if (tn != BLOW_NONE) {
                name_at(v->ast, tn, tb, sizeof(tb));
            } else {
                snprintf(tb, sizeof(tb), "non-numeric type");
            }
            diag(v, "E0203", n->span, "cannot cast `%s` to `%s`", fb, tb);
        }
        break;
    }
    case N_RANGE:
        check_expr(v, n->as.range.lo);
        check_expr(v, n->as.range.hi);
        break;
    case N_LIST:
        for (uint32_t i = 0; i < n->as.list.items.count; i++) {
            check_expr(v, v->ast->extra[n->as.list.items.start + i]);
        }
        break;
    case N_MAP:
        for (uint32_t i = 0; i < n->as.map.entries.count; i++) {
            NodeId eid = v->ast->extra[n->as.map.entries.start + i];
            AstNode *e = &v->ast->nodes[eid];
            check_expr(v, e->as.map_entry.key);
            check_expr(v, e->as.map_entry.value);
        }
        break;
    default:
        break;
    }
}

void check_condition(V *v, NodeId cond, const char *what) {
    if (cond == BLOW_NONE || cond >= v->ast->node_count) {
        return;
    }
    Ty t = infer_expr(v, cond);
    if (t.kind != TY_UNKNOWN && t.kind != TY_BOOL) {
        char tb[64];
        ty_display(v, t, tb, sizeof(tb));
        diag(v, "E0203", v->ast->nodes[cond].span,
             "`%s` condition must be bool, got `%s`", what, tb);
    }
}
