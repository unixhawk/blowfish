#include <string.h>

#include "aot.h"

/*
 * Conservative free-name analysis for a lambda body. Pass one records every
 * name declared inside the lambda (params, locals, loop variables, catch
 * names and pattern bindings). Pass two records identifiers that are used but
 * not declared locally. Scoping is approximated: a name declared anywhere in
 * the lambda counts as local everywhere in it.
 */

typedef struct {
    StrId    decl[64];
    uint32_t nd;
    StrId    use[16];
    uint32_t nu;
} Cap;

static bool has(StrId *v, uint32_t n, StrId x) {
    for (uint32_t i = 0; i < n; i++) {
        if (v[i] == x) return true;
    }
    return false;
}

static void add(StrId *v, uint32_t *n, uint32_t max, StrId x) {
    if (x == BLOW_NONE || *n == max || has(v, *n, x)) return;
    v[(*n)++] = x;
}

static bool walk_expr(Cap *c, Ast *ast, NodeId id);
static bool walk_stmt(Cap *c, Ast *ast, NodeId id, bool decl);

static bool walk_items(Cap *c, Ast *ast, IdRange r) {
    for (uint32_t i = 0; i < r.count; i++) {
        if (!walk_expr(c, ast, ast->extra[r.start + i])) return false;
    }
    return true;
}

static void decl_pat(Cap *c, Ast *ast, NodeId id) {
    AstNode *n = &ast->nodes[id];
    if (n->kind == N_PAT_IDENT) add(c->decl, &c->nd, 64, n->as.pat_ident.name);
    if (n->kind != N_PAT_VARIANT) return;
    for (uint32_t i = 0; i < n->as.pat_variant.args.count; i++) {
        decl_pat(c, ast, ast->extra[n->as.pat_variant.args.start + i]);
    }
}

static bool walk_expr(Cap *c, Ast *ast, NodeId id) {
    AstNode *n = &ast->nodes[id];
    switch (n->kind) {
    case N_IDENT:
        if (!has(c->decl, c->nd, n->as.ident.name)) {
            add(c->use, &c->nu, 16, n->as.ident.name);
        }
        return true;
    case N_UNARY: return walk_expr(c, ast, n->as.unary.operand);
    case N_BINARY:
        return walk_expr(c, ast, n->as.binary.lhs) &&
               walk_expr(c, ast, n->as.binary.rhs);
    case N_CAST: return walk_expr(c, ast, n->as.cast.value);
    case N_MEMBER: return walk_expr(c, ast, n->as.member.object);
    case N_INDEX:
        return walk_expr(c, ast, n->as.index.object) &&
               walk_expr(c, ast, n->as.index.index);
    case N_LIST: return walk_items(c, ast, n->as.list.items);
    case N_MAP: return walk_items(c, ast, n->as.map.entries);
    case N_MAP_ENTRY:
        return walk_expr(c, ast, n->as.map_entry.key) &&
               walk_expr(c, ast, n->as.map_entry.value);
    case N_RANGE:
        return walk_expr(c, ast, n->as.range.lo) &&
               walk_expr(c, ast, n->as.range.hi);
    case N_ARG: return walk_expr(c, ast, n->as.arg.value);
    case N_CALL:
        return walk_expr(c, ast, n->as.call.callee) &&
               walk_items(c, ast, n->as.call.args);
    case N_MATCH: {
        if (!walk_expr(c, ast, n->as.match.scrutinee)) return false;
        for (uint32_t i = 0; i < n->as.match.arms.count; i++) {
            NodeId aid = ast->extra[n->as.match.arms.start + i];
            AstNode *arm = &ast->nodes[aid];
            if (!walk_stmt(c, ast, arm->as.match_arm.body, false)) return false;
        }
        return true;
    }
    case N_FUNC:
        return false;
    default:
        return true;
    }
}

static bool walk_stmt(Cap *c, Ast *ast, NodeId id, bool decl) {
    AstNode *n = &ast->nodes[id];
    if (decl) {
        switch (n->kind) {
        case N_BLOCK:
            for (uint32_t i = 0; i < n->as.block.stmts.count; i++) {
                if (!walk_stmt(c, ast, ast->extra[n->as.block.stmts.start + i],
                               true)) return false;
            }
            return true;
        case N_VAL: case N_VAR: case N_CONST:
            add(c->decl, &c->nd, 64, n->as.var.name);
            return true;
        case N_FOR:
            add(c->decl, &c->nd, 64, n->as.for_.name);
            if (n->as.for_.has_second) add(c->decl, &c->nd, 64, n->as.for_.name2);
            return walk_stmt(c, ast, n->as.for_.body, true);
        case N_IF:
            return walk_stmt(c, ast, n->as.if_.then_block, true) &&
                   (!n->as.if_.has_else ||
                    walk_stmt(c, ast, n->as.if_.else_stmt, true));
        case N_WHILE: return walk_stmt(c, ast, n->as.while_.body, true);
        case N_REPEAT: return walk_stmt(c, ast, n->as.repeat.body, true);
        case N_TRY:
            add(c->decl, &c->nd, 64, n->as.try_.catch_name);
            return walk_stmt(c, ast, n->as.try_.body, true) &&
                   walk_stmt(c, ast, n->as.try_.catch_body, true);
        case N_MATCH:
            for (uint32_t i = 0; i < n->as.match.arms.count; i++) {
                NodeId aid = ast->extra[n->as.match.arms.start + i];
                AstNode *arm = &ast->nodes[aid];
                decl_pat(c, ast, arm->as.match_arm.pattern);
                if (!walk_stmt(c, ast, arm->as.match_arm.body, true)) return false;
            }
            return true;
        default: return true;
        }
    }
    switch (n->kind) {
    case N_BLOCK:
        for (uint32_t i = 0; i < n->as.block.stmts.count; i++) {
            if (!walk_stmt(c, ast, ast->extra[n->as.block.stmts.start + i],
                           false)) return false;
        }
        return true;
    case N_VAL: case N_VAR: case N_CONST:
        return n->as.var.init == BLOW_NONE ||
               walk_expr(c, ast, n->as.var.init);
    case N_ASSIGN:
        return walk_expr(c, ast, n->as.assign.target) &&
               walk_expr(c, ast, n->as.assign.value);
    case N_EXPR_STMT: return walk_expr(c, ast, n->as.expr_stmt.expr);
    case N_RETURN:
        return !n->as.ret.has_value || walk_expr(c, ast, n->as.ret.value);
    case N_THROW: return walk_expr(c, ast, n->as.throw_.value);
    case N_IF:
        return walk_expr(c, ast, n->as.if_.cond) &&
               walk_stmt(c, ast, n->as.if_.then_block, false) &&
               (!n->as.if_.has_else ||
                walk_stmt(c, ast, n->as.if_.else_stmt, false));
    case N_WHILE:
        return walk_expr(c, ast, n->as.while_.cond) &&
               walk_stmt(c, ast, n->as.while_.body, false);
    case N_FOR:
        return walk_expr(c, ast, n->as.for_.iterable) &&
               walk_stmt(c, ast, n->as.for_.body, false);
    case N_REPEAT:
        return walk_stmt(c, ast, n->as.repeat.body, false) &&
               walk_expr(c, ast, n->as.repeat.cond);
    case N_MATCH: return walk_expr(c, ast, id);
    case N_TRY:
        return walk_stmt(c, ast, n->as.try_.body, false) &&
               walk_stmt(c, ast, n->as.try_.catch_body, false);
    case N_FUNC: return false;
    default: return true;
    }
}

bool aot_capture_names(Aot *a, AstNode *fn, StrId *out, uint32_t *count) {
    Cap c;
    memset(&c, 0, sizeof(c));
    for (uint32_t i = 0; i < fn->as.func.params.count; i++) {
        NodeId pid = a->ast->extra[fn->as.func.params.start + i];
        add(c.decl, &c.nd, 64, a->ast->nodes[pid].as.param.name);
    }
    bool ok;
    if (fn->as.func.expr_body) {
        ok = walk_expr(&c, a->ast, fn->as.func.body_expr);
    } else {
        if (!walk_stmt(&c, a->ast, fn->as.func.body, true)) {
            aot_error(a, fn->span, "unsupported declaration in a function value");
            return false;
        }
        ok = walk_stmt(&c, a->ast, fn->as.func.body, false);
    }
    if (!ok) {
        aot_error(a, fn->span,
                  "nested function values are not supported by the AOT core");
        return false;
    }
    *count = c.nu;
    for (uint32_t i = 0; i < c.nu; i++) out[i] = c.use[i];
    return true;
}
