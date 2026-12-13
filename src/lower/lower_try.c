#include "lower_internal.h"

static void emit_set(L *l, Binding *b) {
    emit_op(l, b->global ? OP_SET_GLOBAL : OP_SET_LOCAL);
    emit_u32(l, (uint32_t)b->index);
}

void try_pop_to(L *l, size_t depth) {
    if (l->try_depth <= depth) {
        return;
    }
    size_t n = l->try_depth - depth;
    for (size_t i = 0; i < n; i++) {
        emit_op(l, OP_END_TRY);
    }
}

void compile_try(L *l, AstNode *n) {
    emit_op(l, OP_TRY);
    uint32_t handler = l->chunk->count;
    emit_u32(l, 0);

    l->try_depth++;
    compile_block(l, n->as.try_.body);
    l->try_depth--;
    emit_op(l, OP_END_TRY);

    emit_op(l, OP_JUMP);
    uint32_t end = l->chunk->count;
    emit_u32(l, 0);

    patch_u32(l, handler, l->chunk->count);

    Scope scope;
    l_scope_push(l, &scope);
    Binding *b = l_declare(l, n->as.try_.catch_name);
    emit_set(l, b);
    compile_block(l, n->as.try_.catch_body);
    l_scope_pop(l, &scope);

    patch_u32(l, end, l->chunk->count);
}
