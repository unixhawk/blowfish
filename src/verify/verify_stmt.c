#include "verify_internal.h"

void check_block(V *v, NodeId id) {
    if (id == BLOW_NONE || id >= v->ast->node_count) {
        return;
    }
    AstNode *b = &v->ast->nodes[id];
    if (b->kind != N_BLOCK) {
        return;
    }

    Scope scope;
    scope_push(v, &scope);

    for (uint32_t i = 0; i < b->as.block.stmts.count; i++) {
        check_stmt(v, v->ast->extra[b->as.block.stmts.start + i]);
    }

    scope_pop(v, &scope);
}

void check_stmt(V *v, NodeId id) {
    if (id == BLOW_NONE || id >= v->ast->node_count) {
        return;
    }
    AstNode *n = &v->ast->nodes[id];

    switch (n->kind) {
    case N_BLOCK:
        check_block(v, id);
        break;
    case N_VAL:
    case N_VAR:
    case N_CONST: {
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
        Sym *sym = declare(v, n->as.var.name,
                           n->kind == N_CONST ? SYM_CONST : SYM_VAR, -1,
                           n->span);
        if (n->as.var.has_type) {
            sym->type = n->as.var.type;
        } else {
            infer_store(v, sym, n->as.var.init);
        }
        sym->is_mutable = n->kind == N_VAR;
        break;
    }
    case N_FUNC: {
        Sym *sym = declare(v, n->as.func.name, SYM_FUNC,
                           (int)n->as.func.params.count, n->span);
        sym->node = id;
        if (n->as.func.has_ret) {
            sym->type = n->as.func.ret;
        }
        check_func_body(v, n);
        break;
    }
    case N_EXPR_STMT:
        check_expr(v, n->as.expr_stmt.expr);
        break;
    case N_ASSIGN:
        check_assign(v, n);
        break;
    case N_THROW:
        check_expr(v, n->as.throw_.value);
        break;
    case N_RETURN:
        if (n->as.ret.has_value) {
            check_expr(v, n->as.ret.value);
            if (v->current_ret != BLOW_NONE) {
                Ty want = ty_from_type(v, v->current_ret);
                Ty got = infer_expr(v, n->as.ret.value);
                if (!ty_assignable(v, want, got)) {
                    char wb[64], gb[64];
                    ty_display(v, want, wb, sizeof(wb));
                    ty_display(v, got, gb, sizeof(gb));
                    diag(v, "E0203", n->span,
                         "return type mismatch: expected `%s`, got `%s`", wb,
                         gb);
                }
            }
        } else if (v->current_ret != BLOW_NONE) {
            Ty want = ty_from_type(v, v->current_ret);
            if (!ty_assignable(v, want, (Ty){TY_NIL, NULL})) {
                char wb[64];
                ty_display(v, want, wb, sizeof(wb));
                diag(v, "E0203", n->span,
                     "return type mismatch: expected `%s`, got `nil`", wb);
            }
        }
        break;
    case N_IF:
        check_expr(v, n->as.if_.cond);
        check_condition(v, n->as.if_.cond, "if");
        check_block(v, n->as.if_.then_block);
        if (n->as.if_.has_else) {
            check_stmt(v, n->as.if_.else_stmt);
        }
        break;
    case N_WHILE:
        check_expr(v, n->as.while_.cond);
        check_condition(v, n->as.while_.cond, "while");
        v->loop_depth++;
        check_block(v, n->as.while_.body);
        v->loop_depth--;
        break;
    case N_FOR: {
        check_expr(v, n->as.for_.iterable);
        Scope scope;
        scope_push(v, &scope);
        declare(v, n->as.for_.name, SYM_VAR, -1, n->span);
        if (n->as.for_.has_second) {
            declare(v, n->as.for_.name2, SYM_VAR, -1, n->span);
        }
        v->loop_depth++;
        check_block(v, n->as.for_.body);
        v->loop_depth--;
        scope_pop(v, &scope);
        break;
    }
    case N_REPEAT:
        v->loop_depth++;
        check_block(v, n->as.repeat.body);
        v->loop_depth--;
        check_expr(v, n->as.repeat.cond);
        break;
    case N_BREAK:
        if (v->loop_depth == 0) {
            diag(v, "E0220", n->span, "`break` outside a loop");
        }
        break;
    case N_CONTINUE:
        if (v->loop_depth == 0) {
            diag(v, "E0220", n->span, "`continue` outside a loop");
        }
        break;
    case N_WAIT:
        check_expr(v, n->as.wait.cond);
        check_condition(v, n->as.wait.cond, "wait until");
        diag(v, "E0400", n->span,
             "`wait until` is not supported by bytecode v0");
        break;
    case N_RAW:
        check_block(v, n->as.raw_.body);
        break;
    case N_TRY:
        check_block(v, n->as.try_.body);
        {
            Scope scope;
            scope_push(v, &scope);
            declare(v, n->as.try_.catch_name, SYM_VAR, -1, n->span);
            check_block(v, n->as.try_.catch_body);
            scope_pop(v, &scope);
        }
        break;
    case N_MATCH: {
        check_expr(v, n->as.match.scrutinee);
        check_match(v, n);
        Ty scrut = infer_expr(v, n->as.match.scrutinee);
        for (uint32_t i = 0; i < n->as.match.arms.count; i++) {
            NodeId aid = v->ast->extra[n->as.match.arms.start + i];
            AstNode *arm = &v->ast->nodes[aid];
            Scope scope;
            scope_push(v, &scope);
            bind_pattern(v, arm->as.match_arm.pattern, scrut);
            check_block(v, arm->as.match_arm.body);
            scope_pop(v, &scope);
        }
        break;
    }
    default:
        break;
    }
}
