#include <stdlib.h>

#include "verify_internal.h"

static bool is_self(V *v, NodeId id) {
    if (id == BLOW_NONE || id >= v->ast->node_count) {
        return false;
    }
    AstNode *n = &v->ast->nodes[id];
    return n->kind == N_IDENT && str_is_c(v->ast, n->as.ident.name, "self");
}

bool class_method_mutates(V *v, Sym *cls, StrId name);
static bool expr_mutates(V *v, NodeId id, Sym *cls);
static bool stmt_mutates(V *v, NodeId id, Sym *cls);

static bool block_mutates(V *v, NodeId id, Sym *cls) {
    if (id == BLOW_NONE || id >= v->ast->node_count) {
        return false;
    }
    AstNode *b = &v->ast->nodes[id];
    if (b->kind != N_BLOCK) {
        return stmt_mutates(v, id, cls);
    }
    for (uint32_t i = 0; i < b->as.block.stmts.count; i++) {
        if (stmt_mutates(v, v->ast->extra[b->as.block.stmts.start + i],
                         cls)) {
            return true;
        }
    }
    return false;
}

static bool expr_mutates(V *v, NodeId id, Sym *cls) {
    if (id == BLOW_NONE || id >= v->ast->node_count) {
        return false;
    }
    AstNode *n = &v->ast->nodes[id];
    switch (n->kind) {
    case N_CALL: {
        AstNode *c = &v->ast->nodes[n->as.call.callee];
        if (c->kind == N_MEMBER && is_self(v, c->as.member.object) &&
            class_method_mutates(v, cls, c->as.member.name)) {
            return true;
        }
        if (expr_mutates(v, n->as.call.callee, cls)) {
            return true;
        }
        for (uint32_t i = 0; i < n->as.call.args.count; i++) {
            NodeId aid = v->ast->extra[n->as.call.args.start + i];
            if (expr_mutates(v, v->ast->nodes[aid].as.arg.value, cls)) {
                return true;
            }
        }
        return false;
    }
    case N_UNARY:
        return expr_mutates(v, n->as.unary.operand, cls);
    case N_BINARY:
        return expr_mutates(v, n->as.binary.lhs, cls) ||
               expr_mutates(v, n->as.binary.rhs, cls);
    case N_CAST:
        return expr_mutates(v, n->as.cast.value, cls);
    case N_MEMBER:
        return expr_mutates(v, n->as.member.object, cls);
    case N_INDEX:
        return expr_mutates(v, n->as.index.object, cls) ||
               expr_mutates(v, n->as.index.index, cls);
    case N_LIST:
        for (uint32_t i = 0; i < n->as.list.items.count; i++) {
            if (expr_mutates(v, v->ast->extra[n->as.list.items.start + i],
                             cls)) {
                return true;
            }
        }
        return false;
    case N_MAP:
        for (uint32_t i = 0; i < n->as.map.entries.count; i++) {
            NodeId eid = v->ast->extra[n->as.map.entries.start + i];
            AstNode *e = &v->ast->nodes[eid];
            if (expr_mutates(v, e->as.map_entry.key, cls) ||
                expr_mutates(v, e->as.map_entry.value, cls)) {
                return true;
            }
        }
        return false;
    case N_RANGE:
        return expr_mutates(v, n->as.range.lo, cls) ||
               expr_mutates(v, n->as.range.hi, cls);
    default:
        return false;
    }
}

static bool stmt_mutates(V *v, NodeId id, Sym *cls) {
    if (id == BLOW_NONE || id >= v->ast->node_count) {
        return false;
    }
    AstNode *n = &v->ast->nodes[id];
    switch (n->kind) {
    case N_BLOCK:
        return block_mutates(v, id, cls);
    case N_ASSIGN: {
        AstNode *t = &v->ast->nodes[n->as.assign.target];
        if (t->kind == N_MEMBER && is_self(v, t->as.member.object)) {
            return true;
        }
        return expr_mutates(v, n->as.assign.value, cls);
    }
    case N_EXPR_STMT:
        return expr_mutates(v, n->as.expr_stmt.expr, cls);
    case N_RETURN:
        return n->as.ret.has_value &&
               expr_mutates(v, n->as.ret.value, cls);
    case N_VAL:
    case N_VAR:
    case N_CONST:
        return expr_mutates(v, n->as.var.init, cls);
    case N_IF:
        return expr_mutates(v, n->as.if_.cond, cls) ||
               block_mutates(v, n->as.if_.then_block, cls) ||
               (n->as.if_.has_else &&
                stmt_mutates(v, n->as.if_.else_stmt, cls));
    case N_WHILE:
        return expr_mutates(v, n->as.while_.cond, cls) ||
               block_mutates(v, n->as.while_.body, cls);
    case N_FOR:
        return expr_mutates(v, n->as.for_.iterable, cls) ||
               block_mutates(v, n->as.for_.body, cls);
    case N_MATCH:
        if (expr_mutates(v, n->as.match.scrutinee, cls)) {
            return true;
        }
        for (uint32_t i = 0; i < n->as.match.arms.count; i++) {
            NodeId aid = v->ast->extra[n->as.match.arms.start + i];
            if (block_mutates(v,
                              v->ast->nodes[aid].as.match_arm.body, cls)) {
                return true;
            }
        }
        return false;
    case N_TRY:
        return block_mutates(v, n->as.try_.body, cls) ||
               block_mutates(v, n->as.try_.catch_body, cls);
    case N_REPEAT:
        return block_mutates(v, n->as.repeat.body, cls) ||
               expr_mutates(v, n->as.repeat.cond, cls);
    default:
        return false;
    }
}

bool class_method_mutates(V *v, Sym *cls, StrId name) {
    if (!cls || cls->node == BLOW_NONE || cls->node >= v->ast->node_count) {
        return false;
    }
    AstNode *c = &v->ast->nodes[cls->node];
    if (c->kind != N_CLASS) {
        return false;
    }
    NodeId mid = verify_find_class_method(v, c, name);
    if (mid == BLOW_NONE) {
        return false;
    }
    for (size_t i = 0; i < v->mut_count; i++) {
        if (v->mut_stack[i] == mid) {
            return false; /* cycle: conservative, do not report mutation */
        }
    }
    if (v->mut_count == v->mut_cap) {
        size_t cap = v->mut_cap ? v->mut_cap * 2 : 8;
        NodeId *p = (NodeId *)realloc(v->mut_stack, cap * sizeof(NodeId));
        if (!p) {
            return false;
        }
        v->mut_stack = p;
        v->mut_cap = cap;
    }
    v->mut_stack[v->mut_count++] = mid;

    AstNode *m = &v->ast->nodes[mid];
    bool mut = m->as.func.expr_body
                   ? expr_mutates(v, m->as.func.body_expr, cls)
                   : block_mutates(v, m->as.func.body, cls);

    v->mut_count--;
    return mut;
}
