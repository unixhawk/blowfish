#include <stdbool.h>

#include "aot.h"

#define MAX_CAND 16

static bool string_var(Aot *a, AstNode *n) {
    if (n->kind != N_VAR) return false;
    if (n->as.var.has_type) return aot_type(a, n->as.var.type) == AOT_STRING;
    return n->as.var.init != BLOW_NONE &&
           a->ast->nodes[n->as.var.init].kind == N_STRING;
}

static void add_cand(StrId *names, bool *dup, uint32_t *count, StrId name) {
    for (uint32_t i = 0; i < *count; i++) {
        if (names[i] == name) { dup[i] = true; return; }
    }
    if (*count < MAX_CAND) {
        names[*count] = name;
        dup[*count] = false;
        (*count)++;
    }
}

static void collect(Aot *a, NodeId id, StrId *names, bool *dup,
                    uint32_t *count) {
    if (id == BLOW_NONE || id >= a->ast->node_count) return;
    AstNode *n = &a->ast->nodes[id];
    switch (n->kind) {
    case N_PROGRAM:
        for (uint32_t i = 0; i < n->as.program.decls.count; i++) {
            NodeId d = a->ast->extra[n->as.program.decls.start + i];
            AstNode *dn = &a->ast->nodes[d];
            if (dn->kind == N_FUNC || dn->kind == N_CLASS ||
                dn->kind == N_ENUM || dn->kind == N_INTERFACE ||
                dn->kind == N_EXTERN || dn->kind == N_NATIVE) continue;
            collect(a, d, names, dup, count);
        }
        return;
    case N_BLOCK:
        for (uint32_t i = 0; i < n->as.block.stmts.count; i++) {
            collect(a, a->ast->extra[n->as.block.stmts.start + i],
                    names, dup, count);
        }
        return;
    case N_VAR:
        if (string_var(a, n)) add_cand(names, dup, count, n->as.var.name);
        return;
    case N_IF:
        collect(a, n->as.if_.then_block, names, dup, count);
        if (n->as.if_.has_else) collect(a, n->as.if_.else_stmt, names, dup, count);
        return;
    case N_WHILE:
        collect(a, n->as.while_.body, names, dup, count);
        return;
    case N_FOR:
        collect(a, n->as.for_.body, names, dup, count);
        return;
    case N_REPEAT:
        collect(a, n->as.repeat.body, names, dup, count);
        return;
    case N_TRY:
        collect(a, n->as.try_.body, names, dup, count);
        collect(a, n->as.try_.catch_body, names, dup, count);
        return;
    default:
        return;
    }
}

void aot_plan_strbufs(Aot *a, NodeId root) {
    StrId names[MAX_CAND];
    bool dup[MAX_CAND];
    uint32_t count = 0;
    a->nstrbuf = 0;
    collect(a, root, names, dup, &count);
    for (uint32_t i = 0; i < count && a->nstrbuf < 16; i++) {
        if (dup[i]) continue;
        if (aot_strbuf_scan(a, names[i], root))
            a->strbuf_names[a->nstrbuf++] = names[i];
    }
}

bool aot_is_strbuf_name(Aot *a, StrId name) {
    for (uint32_t i = 0; i < a->nstrbuf; i++) {
        if (a->strbuf_names[i] == name) return true;
    }
    return false;
}
