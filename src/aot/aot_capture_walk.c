#include "aot_capture_int.h"

static bool walk_items(Cap *c, Ast *ast, IdRange r) {
    for (uint32_t i = 0; i < r.count; i++) {
        if (!aot_cap_walk_expr(c, ast, ast->extra[r.start + i])) return false;
    }
    return true;
}

void aot_cap_decl_pat(Cap *c, Ast *ast, NodeId id) {
    AstNode *n = &ast->nodes[id];
    if (n->kind == N_PAT_IDENT) {
        aot_cap_add(c, c->decl, &c->nd, 64, n->as.pat_ident.name);
    }
    if (n->kind != N_PAT_VARIANT) return;
    for (uint32_t i = 0; i < n->as.pat_variant.args.count; i++) {
        aot_cap_decl_pat(c, ast,
                         ast->extra[n->as.pat_variant.args.start + i]);
    }
}

static bool merge_nested(Cap *c, Ast *ast, NodeId id) {
    Cap inner;
    if (!aot_cap_collect(ast, &ast->nodes[id], &inner)) return false;
    if (inner.overflow) {
        c->overflow = true;
        return true;
    }
    for (uint32_t i = 0; i < inner.nu; i++) {
        if (!aot_cap_has(c->decl, c->nd, inner.use[i])) {
            aot_cap_add(c, c->use, &c->nu, AOT_CAP_USE, inner.use[i]);
        }
    }
    return true;
}

bool aot_cap_walk_expr(Cap *c, Ast *ast, NodeId id) {
    AstNode *n = &ast->nodes[id];
    switch (n->kind) {
    case N_IDENT:
        if (!aot_cap_has(c->decl, c->nd, n->as.ident.name)) {
            aot_cap_add(c, c->use, &c->nu, AOT_CAP_USE, n->as.ident.name);
        }
        return true;
    case N_UNARY: return aot_cap_walk_expr(c, ast, n->as.unary.operand);
    case N_BINARY:
        return aot_cap_walk_expr(c, ast, n->as.binary.lhs) &&
               aot_cap_walk_expr(c, ast, n->as.binary.rhs);
    case N_CAST: return aot_cap_walk_expr(c, ast, n->as.cast.value);
    case N_MEMBER: return aot_cap_walk_expr(c, ast, n->as.member.object);
    case N_INDEX:
        return aot_cap_walk_expr(c, ast, n->as.index.object) &&
               aot_cap_walk_expr(c, ast, n->as.index.index);
    case N_LIST: return walk_items(c, ast, n->as.list.items);
    case N_MAP: return walk_items(c, ast, n->as.map.entries);
    case N_MAP_ENTRY:
        return aot_cap_walk_expr(c, ast, n->as.map_entry.key) &&
               aot_cap_walk_expr(c, ast, n->as.map_entry.value);
    case N_RANGE:
        return aot_cap_walk_expr(c, ast, n->as.range.lo) &&
               aot_cap_walk_expr(c, ast, n->as.range.hi);
    case N_ARG: return aot_cap_walk_expr(c, ast, n->as.arg.value);
    case N_CALL:
        return aot_cap_walk_expr(c, ast, n->as.call.callee) &&
               walk_items(c, ast, n->as.call.args);
    case N_MATCH: {
        if (!aot_cap_walk_expr(c, ast, n->as.match.scrutinee)) return false;
        for (uint32_t i = 0; i < n->as.match.arms.count; i++) {
            NodeId aid = ast->extra[n->as.match.arms.start + i];
            AstNode *arm = &ast->nodes[aid];
            if (!aot_cap_walk_stmt(c, ast, arm->as.match_arm.body, false)) {
                return false;
            }
        }
        return true;
    }
    case N_FUNC: return merge_nested(c, ast, id);
    default:
        return true;
    }
}

bool aot_cap_walk_stmt(Cap *c, Ast *ast, NodeId id, bool decl) {
    AstNode *n = &ast->nodes[id];
    if (decl) {
        switch (n->kind) {
        case N_BLOCK:
            for (uint32_t i = 0; i < n->as.block.stmts.count; i++) {
                NodeId sid = ast->extra[n->as.block.stmts.start + i];
                if (!aot_cap_walk_stmt(c, ast, sid, true)) return false;
            }
            return true;
        case N_VAL: case N_VAR: case N_CONST:
            aot_cap_add(c, c->decl, &c->nd, 64, n->as.var.name);
            return true;
        case N_FOR:
            aot_cap_add(c, c->decl, &c->nd, 64, n->as.for_.name);
            if (n->as.for_.has_second) {
                aot_cap_add(c, c->decl, &c->nd, 64, n->as.for_.name2);
            }
            return aot_cap_walk_stmt(c, ast, n->as.for_.body, true);
        case N_IF:
            return aot_cap_walk_stmt(c, ast, n->as.if_.then_block, true) &&
                   (!n->as.if_.has_else ||
                    aot_cap_walk_stmt(c, ast, n->as.if_.else_stmt, true));
        case N_WHILE:
            return aot_cap_walk_stmt(c, ast, n->as.while_.body, true);
        case N_REPEAT:
            return aot_cap_walk_stmt(c, ast, n->as.repeat.body, true);
        case N_TRY:
            aot_cap_add(c, c->decl, &c->nd, 64, n->as.try_.catch_name);
            return aot_cap_walk_stmt(c, ast, n->as.try_.body, true) &&
                   aot_cap_walk_stmt(c, ast, n->as.try_.catch_body, true);
        case N_MATCH:
            for (uint32_t i = 0; i < n->as.match.arms.count; i++) {
                NodeId aid = ast->extra[n->as.match.arms.start + i];
                AstNode *arm = &ast->nodes[aid];
                aot_cap_decl_pat(c, ast, arm->as.match_arm.pattern);
                if (!aot_cap_walk_stmt(c, ast, arm->as.match_arm.body, true)) {
                    return false;
                }
            }
            return true;
        default: return true;
        }
    }
    switch (n->kind) {
    case N_BLOCK:
        for (uint32_t i = 0; i < n->as.block.stmts.count; i++) {
            NodeId sid = ast->extra[n->as.block.stmts.start + i];
            if (!aot_cap_walk_stmt(c, ast, sid, false)) return false;
        }
        return true;
    case N_VAL: case N_VAR: case N_CONST:
        return n->as.var.init == BLOW_NONE ||
               aot_cap_walk_expr(c, ast, n->as.var.init);
    case N_ASSIGN:
        return aot_cap_walk_expr(c, ast, n->as.assign.target) &&
               aot_cap_walk_expr(c, ast, n->as.assign.value);
    case N_EXPR_STMT:
        return aot_cap_walk_expr(c, ast, n->as.expr_stmt.expr);
    case N_RETURN:
        return !n->as.ret.has_value ||
               aot_cap_walk_expr(c, ast, n->as.ret.value);
    case N_THROW:
        return aot_cap_walk_expr(c, ast, n->as.throw_.value);
    case N_IF:
        return aot_cap_walk_expr(c, ast, n->as.if_.cond) &&
               aot_cap_walk_stmt(c, ast, n->as.if_.then_block, false) &&
               (!n->as.if_.has_else ||
                aot_cap_walk_stmt(c, ast, n->as.if_.else_stmt, false));
    case N_WHILE:
        return aot_cap_walk_expr(c, ast, n->as.while_.cond) &&
               aot_cap_walk_stmt(c, ast, n->as.while_.body, false);
    case N_FOR:
        return aot_cap_walk_expr(c, ast, n->as.for_.iterable) &&
               aot_cap_walk_stmt(c, ast, n->as.for_.body, false);
    case N_REPEAT:
        return aot_cap_walk_stmt(c, ast, n->as.repeat.body, false) &&
               aot_cap_walk_expr(c, ast, n->as.repeat.cond);
    case N_MATCH: return aot_cap_walk_expr(c, ast, id);
    case N_TRY:
        return aot_cap_walk_stmt(c, ast, n->as.try_.body, false) &&
               aot_cap_walk_stmt(c, ast, n->as.try_.catch_body, false);
    case N_FUNC: return merge_nested(c, ast, id);
    default: return true;
    }
}
