#include "aot.h"

static bool has_try(Aot *a, NodeId id) {
    if (id == BLOW_NONE || id >= a->ast->node_count) return false;
    AstNode *n = &a->ast->nodes[id];
    switch (n->kind) {
    case N_PROGRAM:
        for (uint32_t i = 0; i < n->as.program.decls.count; i++) {
            NodeId d = a->ast->extra[n->as.program.decls.start + i];
            AstNode *dn = &a->ast->nodes[d];
            if (dn->kind == N_FUNC || dn->kind == N_CLASS ||
                dn->kind == N_ENUM || dn->kind == N_INTERFACE) continue;
            if (has_try(a, d)) return true;
        }
        return false;
    case N_TRY:
        return true;
    case N_BLOCK:
        for (uint32_t i = 0; i < n->as.block.stmts.count; i++) {
            NodeId s = a->ast->extra[n->as.block.stmts.start + i];
            if (has_try(a, s)) return true;
        }
        return false;
    case N_IF:
        if (has_try(a, n->as.if_.then_block)) return true;
        return n->as.if_.has_else && has_try(a, n->as.if_.else_stmt);
    case N_WHILE:
        return has_try(a, n->as.while_.body);
    case N_FOR:
        return has_try(a, n->as.for_.body);
    case N_REPEAT:
        return has_try(a, n->as.repeat.body);
    case N_MATCH:
        for (uint32_t i = 0; i < n->as.match.arms.count; i++) {
            NodeId aid = a->ast->extra[n->as.match.arms.start + i];
            AstNode *arm = &a->ast->nodes[aid];
            if (has_try(a, arm->as.match_arm.body)) return true;
        }
        return false;
    default:
        return false;
    }
}

bool aot_has_try(Aot *a, NodeId id) { return has_try(a, id); }
