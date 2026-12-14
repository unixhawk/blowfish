#include <stdbool.h>
#include <string.h>

#include "aot.h"

static bool is_ident(Aot *a, NodeId id, StrId name) {
    AstNode *n = &a->ast->nodes[id];
    return n->kind == N_IDENT && n->as.ident.name == name;
}

static bool is_self_concat(Aot *a, AstNode *n, StrId name) {
    if (n->kind != N_ASSIGN || n->as.assign.op != TK_ASSIGN) return false;
    if (!is_ident(a, n->as.assign.target, name)) return false;
    AstNode *v = &a->ast->nodes[n->as.assign.value];
    if (v->kind != N_BINARY || (TokenKind)v->as.binary.op != TK_PLUS) return false;
    return is_ident(a, v->as.binary.lhs, name);
}

static void scan_expr(Aot *a, StrId name, NodeId id, bool *bad);

static void scan_args(Aot *a, StrId name, IdRange args, bool *bad) {
    for (uint32_t i = 0; i < args.count; i++) {
        NodeId aid = a->ast->extra[args.start + i];
        NodeId v = a->ast->nodes[aid].as.arg.value;
        if (!is_ident(a, v, name)) scan_expr(a, name, v, bad);
    }
}

static void scan_expr(Aot *a, StrId name, NodeId id, bool *bad) {
    if (id == BLOW_NONE || id >= a->ast->node_count || *bad) return;
    AstNode *n = &a->ast->nodes[id];
    switch (n->kind) {
    case N_IDENT:
        if (n->as.ident.name == name) *bad = true;
        return;
    case N_CALL: {
        AstNode *cal = &a->ast->nodes[n->as.call.callee];
        if (cal->kind == N_IDENT) {
            uint32_t len = 0;
            const char *s = ast_str(a->ast, cal->as.ident.name, &len);
            bool lenstr = (len == 3 && (!memcmp(s, "len", 3) || !memcmp(s, "str", 3)));
            if (lenstr && n->as.call.args.count == 1) {
                NodeId aid = a->ast->extra[n->as.call.args.start];
                if (is_ident(a, a->ast->nodes[aid].as.arg.value, name)) return;
            }
            if (len == 5 && !memcmp(s, "print", 5)) {
                for (uint32_t i = 0; i < n->as.call.args.count; i++) {
                    NodeId aid = a->ast->extra[n->as.call.args.start + i];
                    NodeId v = a->ast->nodes[aid].as.arg.value;
                    if (!is_ident(a, v, name)) scan_expr(a, name, v, bad);
                }
                return;
            }
        }
        if (cal->kind == N_IDENT) {
            if (cal->as.ident.name == name) *bad = true;
        } else {
            scan_expr(a, name, n->as.call.callee, bad);
        }
        scan_args(a, name, n->as.call.args, bad);
        return;
    }
    case N_BINARY:
        scan_expr(a, name, n->as.binary.lhs, bad);
        scan_expr(a, name, n->as.binary.rhs, bad);
        return;
    case N_UNARY:
        scan_expr(a, name, n->as.unary.operand, bad);
        return;
    case N_MEMBER:
        scan_expr(a, name, n->as.member.object, bad);
        return;
    case N_INDEX:
        scan_expr(a, name, n->as.index.object, bad);
        scan_expr(a, name, n->as.index.index, bad);
        return;
    case N_CAST:
        scan_expr(a, name, n->as.cast.value, bad);
        return;
    case N_LIST:
        for (uint32_t i = 0; i < n->as.list.items.count; i++)
            scan_expr(a, name, a->ast->extra[n->as.list.items.start + i], bad);
        return;
    case N_MAP:
        for (uint32_t i = 0; i < n->as.map.entries.count; i++) {
            NodeId eid = a->ast->extra[n->as.map.entries.start + i];
            AstNode *e = &a->ast->nodes[eid];
            scan_expr(a, name, e->as.map_entry.key, bad);
            scan_expr(a, name, e->as.map_entry.value, bad);
        }
        return;
    case N_RANGE:
        scan_expr(a, name, n->as.range.lo, bad);
        scan_expr(a, name, n->as.range.hi, bad);
        return;
    case N_INT: case N_FLOAT: case N_STRING: case N_BOOL: case N_NIL:
        return;
    default:
        *bad = true;
        return;
    }
}

static void scan_stmt(Aot *a, StrId name, NodeId id, bool *bad) {
    if (id == BLOW_NONE || id >= a->ast->node_count || *bad) return;
    AstNode *n = &a->ast->nodes[id];
    switch (n->kind) {
    case N_PROGRAM:
        for (uint32_t i = 0; i < n->as.program.decls.count; i++) {
            NodeId d = a->ast->extra[n->as.program.decls.start + i];
            AstNode *dn = &a->ast->nodes[d];
            if (dn->kind == N_FUNC || dn->kind == N_CLASS ||
                dn->kind == N_ENUM || dn->kind == N_INTERFACE ||
                dn->kind == N_EXTERN || dn->kind == N_NATIVE) continue;
            scan_stmt(a, name, d, bad);
        }
        return;
    case N_BLOCK:
        for (uint32_t i = 0; i < n->as.block.stmts.count; i++)
            scan_stmt(a, name, a->ast->extra[n->as.block.stmts.start + i], bad);
        return;
    case N_VAR: case N_VAL: case N_CONST:
        if (n->as.var.init != BLOW_NONE)
            scan_expr(a, name, n->as.var.init, bad);
        return;
    case N_ASSIGN:
        if (is_self_concat(a, n, name)) {
            scan_expr(a, name, a->ast->nodes[n->as.assign.value].as.binary.rhs, bad);
            return;
        }
        if (is_ident(a, n->as.assign.target, name)) *bad = true;
        else scan_expr(a, name, n->as.assign.target, bad);
        scan_expr(a, name, n->as.assign.value, bad);
        return;
    case N_EXPR_STMT:
        scan_expr(a, name, n->as.expr_stmt.expr, bad);
        return;
    case N_RETURN:
        scan_expr(a, name, n->as.ret.value, bad);
        return;
    case N_IF:
        scan_expr(a, name, n->as.if_.cond, bad);
        scan_stmt(a, name, n->as.if_.then_block, bad);
        if (n->as.if_.has_else) scan_stmt(a, name, n->as.if_.else_stmt, bad);
        return;
    case N_WHILE:
        scan_expr(a, name, n->as.while_.cond, bad);
        scan_stmt(a, name, n->as.while_.body, bad);
        return;
    case N_FOR:
        if (n->as.for_.name == name ||
            (n->as.for_.has_second && n->as.for_.name2 == name)) *bad = true;
        scan_expr(a, name, n->as.for_.iterable, bad);
        scan_stmt(a, name, n->as.for_.body, bad);
        return;
    case N_REPEAT:
        scan_stmt(a, name, n->as.repeat.body, bad);
        scan_expr(a, name, n->as.repeat.cond, bad);
        return;
    case N_TRY:
        if (n->as.try_.catch_name == name) *bad = true;
        scan_stmt(a, name, n->as.try_.body, bad);
        scan_stmt(a, name, n->as.try_.catch_body, bad);
        return;
    case N_BREAK: case N_CONTINUE:
        return;
    default:
        *bad = true;
        return;
    }
}

bool aot_strbuf_scan(Aot *a, StrId name, NodeId root) {
    bool bad = false;
    scan_stmt(a, name, root, &bad);
    return !bad;
}
