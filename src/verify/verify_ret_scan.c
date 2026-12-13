#include "verify_internal.h"

static bool same_ty(Ty a, Ty b) {
    if (a.kind != b.kind) {
        return false;
    }
    if ((a.kind == TY_CLASS || a.kind == TY_ENUM ||
         a.kind == TY_INTERFACE) &&
        a.sym && b.sym) {
        return a.sym == b.sym;
    }
    return true;
}

static void note_ret(Ty *ret, bool *has, bool *conflict, Ty t) {
    if (t.kind == TY_UNKNOWN) {
        *conflict = true;
        return;
    }
    if (!*has) {
        *ret = t;
        *has = true;
        return;
    }
    if (!same_ty(*ret, t)) {
        *conflict = true;
    }
}

static void scan_block(V *v, NodeId id, Ty *ret, bool *has, bool *conflict);

static void scan_stmt(V *v, NodeId id, Ty *ret, bool *has, bool *conflict) {
    if (id == BLOW_NONE || id >= v->ast->node_count) {
        return;
    }
    AstNode *n = &v->ast->nodes[id];

    switch (n->kind) {
    case N_BLOCK:
        scan_block(v, id, ret, has, conflict);
        break;
    case N_VAL:
    case N_VAR:
    case N_CONST: {
        Sym *s = declare(v, n->as.var.name, SYM_VAR, -1, n->span);
        if (n->as.var.has_type) {
            s->type = n->as.var.type;
        } else {
            infer_store(v, s, n->as.var.init);
        }
        break;
    }
    case N_RETURN:
        note_ret(ret, has, conflict,
                 n->as.ret.has_value ? infer_expr(v, n->as.ret.value)
                                     : (Ty){TY_NIL, NULL});
        break;
    case N_IF:
        scan_block(v, n->as.if_.then_block, ret, has, conflict);
        if (n->as.if_.has_else) {
            scan_stmt(v, n->as.if_.else_stmt, ret, has, conflict);
        }
        break;
    case N_WHILE:
        scan_block(v, n->as.while_.body, ret, has, conflict);
        break;
    case N_FOR: {
        Scope scope;
        scope_push(v, &scope);
        declare(v, n->as.for_.name, SYM_VAR, -1, n->span);
        if (n->as.for_.has_second) {
            declare(v, n->as.for_.name2, SYM_VAR, -1, n->span);
        }
        scan_block(v, n->as.for_.body, ret, has, conflict);
        scope_pop(v, &scope);
        break;
    }
    case N_MATCH: {
        Ty st = infer_expr(v, n->as.match.scrutinee);
        for (uint32_t i = 0; i < n->as.match.arms.count; i++) {
            NodeId aid = v->ast->extra[n->as.match.arms.start + i];
            AstNode *arm = &v->ast->nodes[aid];
            Scope scope;
            scope_push(v, &scope);
            bind_pattern(v, arm->as.match_arm.pattern, st);
            scan_block(v, arm->as.match_arm.body, ret, has, conflict);
            scope_pop(v, &scope);
        }
        break;
    }
    case N_TRY: {
        scan_block(v, n->as.try_.body, ret, has, conflict);
        Scope scope;
        scope_push(v, &scope);
        declare(v, n->as.try_.catch_name, SYM_VAR, -1, n->span);
        scan_block(v, n->as.try_.catch_body, ret, has, conflict);
        scope_pop(v, &scope);
        break;
    }
    case N_REPEAT:
        scan_block(v, n->as.repeat.body, ret, has, conflict);
        break;
    default:
        break;
    }
}

static void scan_block(V *v, NodeId id, Ty *ret, bool *has, bool *conflict) {
    if (id == BLOW_NONE || id >= v->ast->node_count) {
        return;
    }
    AstNode *b = &v->ast->nodes[id];
    if (b->kind != N_BLOCK) {
        scan_stmt(v, id, ret, has, conflict);
        return;
    }
    Scope scope;
    scope_push(v, &scope);
    for (uint32_t i = 0; i < b->as.block.stmts.count; i++) {
        scan_stmt(v, v->ast->extra[b->as.block.stmts.start + i], ret, has,
                  conflict);
    }
    scope_pop(v, &scope);
}

void scan_returns(V *v, AstNode *fn, Ty *ret, bool *has, bool *conflict) {
    if (fn->as.func.expr_body) {
        note_ret(ret, has, conflict, infer_expr(v, fn->as.func.body_expr));
    } else {
        scan_block(v, fn->as.func.body, ret, has, conflict);
    }
}

static bool exits_with_value(V *v, NodeId id) {
    if (id == BLOW_NONE || id >= v->ast->node_count) {
        return false;
    }
    AstNode *n = &v->ast->nodes[id];
    switch (n->kind) {
    case N_RETURN:
        return n->as.ret.has_value;
    case N_THROW:
        return true;
    case N_BLOCK:
        for (uint32_t i = 0; i < n->as.block.stmts.count; i++) {
            if (exits_with_value(v,
                                 v->ast->extra[n->as.block.stmts.start + i])) {
                return true;
            }
        }
        return false;
    case N_IF:
        return exits_with_value(v, n->as.if_.then_block) ||
               (n->as.if_.has_else &&
                exits_with_value(v, n->as.if_.else_stmt));
    case N_WHILE:
        return exits_with_value(v, n->as.while_.body);
    case N_FOR:
        return exits_with_value(v, n->as.for_.body);
    case N_REPEAT:
        return exits_with_value(v, n->as.repeat.body);
    case N_MATCH:
        for (uint32_t i = 0; i < n->as.match.arms.count; i++) {
            NodeId aid = v->ast->extra[n->as.match.arms.start + i];
            if (exits_with_value(v,
                                 v->ast->nodes[aid].as.match_arm.body)) {
                return true;
            }
        }
        return false;
    case N_TRY:
        return exits_with_value(v, n->as.try_.body) ||
               exits_with_value(v, n->as.try_.catch_body);
    case N_RAW:
        return exits_with_value(v, n->as.raw_.body);
    default:
        return false;
    }
}

void check_func_exit(V *v, AstNode *fn) {
    if (!fn->as.func.has_ret || fn->as.func.expr_body) {
        return;
    }
    if (exits_with_value(v, fn->as.func.body)) {
        return;
    }
    char nb[64], rb[64];
    name_at(v->ast, fn->as.func.name, nb, sizeof(nb));
    ty_display(v, ty_from_type(v, fn->as.func.ret), rb, sizeof(rb));
    diag(v, "E0203", fn->span,
         "function `%s` with declared return type `%s` needs a return value",
         nb, rb);
}
