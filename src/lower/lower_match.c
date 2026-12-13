#include <stdlib.h>
#include <string.h>

#include "lower_internal.h"

typedef struct {
    uint32_t *at;
    uint32_t  n;
    uint32_t  cap;
} Pending;

static void emit_set(L *l, Binding *b) {
    emit_op(l, b->global ? OP_SET_GLOBAL : OP_SET_LOCAL);
    emit_u32(l, (uint32_t)b->index);
}

static void emit_get_at(L *l, bool global, int index) {
    emit_op(l, global ? OP_GET_GLOBAL : OP_GET_LOCAL);
    emit_u32(l, (uint32_t)index);
}

static void emit_set_at(L *l, bool global, int index) {
    emit_op(l, global ? OP_SET_GLOBAL : OP_SET_LOCAL);
    emit_u32(l, (uint32_t)index);
}

static void add_pending(L *l, Pending *p) {
    if (p->n == p->cap) {
        uint32_t cap = p->cap ? p->cap * 2 : 8;
        p->at = (uint32_t *)realloc(p->at, cap * sizeof(uint32_t));
        p->cap = cap;
    }
    p->at[p->n++] = l->chunk->count;
}

static void patch_all(L *l, Pending *p) {
    for (uint32_t i = 0; i < p->n; i++) {
        patch_u32(l, p->at[i], l->chunk->count);
    }
    free(p->at);
    memset(p, 0, sizeof(*p));
}

static void expect_false(L *l, Pending *p) {
    emit_op(l, OP_JUMP_IF_FALSE);
    add_pending(l, p);
    emit_u32(l, 0);
}

static void emit_enum_is(L *l, StrId en, StrId variant) {
    emit_op(l, OP_ENUM_IS);
    emit_u32(l, en == BLOW_NONE ? BLOW_NONE : lower_name_id(l, en));
    emit_u32(l, lower_name_id(l, variant));
}

static void bind_ident(L *l, StrId name) {
    Binding *b = l_lookup_local(l->scope, name);
    if (!b) {
        b = l_declare(l, name);
    }
    emit_set(l, b);
}

static void test_pattern(L *l, NodeId pid, bool global, int index,
                         Pending *next);

static void test_arg(L *l, NodeId sid, uint32_t arg, bool global, int index,
                     Pending *next) {
    AstNode *sp = &l->ast->nodes[sid];
    if (sp->kind == N_PAT_WILD) {
        return;
    }
    if (sp->kind == N_PAT_VARIANT) {
        int sub = l->locals++;
        emit_get_at(l, global, index);
        emit_op(l, OP_ENUM_ARG);
        emit_u32(l, arg);
        emit_set_at(l, false, sub);
        test_pattern(l, sid, false, sub, next);
        return;
    }
    emit_get_at(l, global, index);
    emit_op(l, OP_ENUM_ARG);
    emit_u32(l, arg);
    if (sp->kind == N_PAT_IDENT) {
        StrId name = sp->as.pat_ident.name;
        if (lower_variant_exists(l, name)) {
            emit_enum_is(l, sp->as.pat_ident.enum_name, name);
            expect_false(l, next);
        } else {
            bind_ident(l, name);
        }
    } else if (sp->kind == N_PAT_LITERAL) {
        compile_expr(l, sp->as.pat_literal.literal);
        emit_op(l, OP_EQ);
        expect_false(l, next);
    } else {
        diag_l(l, "E0400", sp->span,
               "pattern not supported by bytecode v0");
    }
}

static void test_pattern(L *l, NodeId pid, bool global, int index,
                         Pending *next) {
    AstNode *p = &l->ast->nodes[pid];
    switch (p->kind) {
    case N_PAT_WILD:
        break;
    case N_PAT_IDENT: {
        StrId name = p->as.pat_ident.name;
        if (lower_variant_exists(l, name)) {
            emit_get_at(l, global, index);
            emit_enum_is(l, p->as.pat_ident.enum_name, name);
            expect_false(l, next);
        } else {
            emit_get_at(l, global, index);
            bind_ident(l, name);
        }
        break;
    }
    case N_PAT_LITERAL:
        compile_expr(l, p->as.pat_literal.literal);
        emit_get_at(l, global, index);
        emit_op(l, OP_EQ);
        expect_false(l, next);
        break;
    case N_PAT_VARIANT: {
        emit_get_at(l, global, index);
        emit_enum_is(l, p->as.pat_variant.enum_name,
                     p->as.pat_variant.name);
        expect_false(l, next);
        for (uint32_t i = 0; i < p->as.pat_variant.args.count; i++) {
            NodeId sid = l->ast->extra[p->as.pat_variant.args.start + i];
            test_arg(l, sid, i, global, index, next);
        }
        break;
    }
    default:
        diag_l(l, "E0400", p->span, "pattern not supported by bytecode v0");
        break;
    }
}

void compile_match(L *l, AstNode *n) {
    Scope scope;
    l_scope_push(l, &scope);

    StrId tmp_name = ast_str_add(l->ast, "$match", 6);
    compile_expr(l, n->as.match.scrutinee);
    Binding *tmp = l_declare(l, tmp_name);
    emit_set(l, tmp);

    Pending ends;
    memset(&ends, 0, sizeof(ends));

    for (uint32_t i = 0; i < n->as.match.arms.count; i++) {
        NodeId aid = l->ast->extra[n->as.match.arms.start + i];
        AstNode *arm = &l->ast->nodes[aid];

        Scope arm_scope;
        l_scope_push(l, &arm_scope);

        Pending next;
        memset(&next, 0, sizeof(next));
        test_pattern(l, arm->as.match_arm.pattern, tmp->global, tmp->index,
                     &next);
        compile_block(l, arm->as.match_arm.body);

        emit_op(l, OP_JUMP);
        add_pending(l, &ends);
        emit_u32(l, 0);

        patch_all(l, &next);
        l_scope_pop(l, &arm_scope);
    }

    patch_all(l, &ends);
    l_scope_pop(l, &scope);
}
