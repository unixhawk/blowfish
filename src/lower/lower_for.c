#include "lower_internal.h"

static void emit_get(L *l, Binding *b) {
    emit_op(l, b->global ? OP_GET_GLOBAL : OP_GET_LOCAL);
    emit_u32(l, (uint32_t)b->index);
}

static void emit_set(L *l, Binding *b) {
    emit_op(l, b->global ? OP_SET_GLOBAL : OP_SET_LOCAL);
    emit_u32(l, (uint32_t)b->index);
}

static void compile_range_for(L *l, AstNode *n, AstNode *iter) {
    Scope scope;
    l_scope_push(l, &scope);
    loop_push(l);

    compile_expr(l, iter->as.range.lo);
    Binding *var = l_declare(l, n->as.for_.name);
    emit_set(l, var);

    compile_expr(l, iter->as.range.hi);
    StrId end_name = ast_str_add(l->ast, "$end", 4);
    Binding *end = l_declare(l, end_name);
    emit_set(l, end);

    uint32_t loop = l->chunk->count;
    emit_get(l, var);
    emit_get(l, end);
    emit_op(l, iter->as.range.inclusive ? OP_LE : OP_LT);
    emit_op(l, OP_JUMP_IF_FALSE);
    uint32_t exit = l->chunk->count;
    emit_u32(l, 0);

    compile_block(l, n->as.for_.body);

    loop_set_continue(l, l->chunk->count);
    emit_get(l, var);
    emit_op(l, OP_CONST);
    emit_u32(l, add_const(l, value_int(1)));
    emit_op(l, OP_ADD);
    emit_set(l, var);

    emit_op(l, OP_JUMP);
    emit_u32(l, loop);
    patch_u32(l, exit, l->chunk->count);
    loop_finish(l);

    l_scope_pop(l, &scope);
}

static void compile_list_for(L *l, AstNode *n) {
    Scope scope;
    l_scope_push(l, &scope);
    loop_push(l);

    StrId list_name = ast_str_add(l->ast, "$list", 5);
    StrId idx_name = ast_str_add(l->ast, "$i", 2);

    compile_expr(l, n->as.for_.iterable);
    Binding *lst = l_declare(l, list_name);
    emit_set(l, lst);

    emit_op(l, OP_CONST);
    emit_u32(l, add_const(l, value_int(0)));
    Binding *idx = l_declare(l, idx_name);
    emit_set(l, idx);

    Binding *var = l_declare(l, n->as.for_.name);

    uint32_t loop = l->chunk->count;
    emit_get(l, idx);
    emit_get(l, lst);
    emit_op(l, OP_LEN);
    emit_op(l, OP_LT);
    emit_op(l, OP_JUMP_IF_FALSE);
    uint32_t exit = l->chunk->count;
    emit_u32(l, 0);

    emit_get(l, lst);
    emit_get(l, idx);
    emit_op(l, OP_INDEX);
    emit_set(l, var);

    compile_block(l, n->as.for_.body);

    loop_set_continue(l, l->chunk->count);
    emit_get(l, idx);
    emit_op(l, OP_CONST);
    emit_u32(l, add_const(l, value_int(1)));
    emit_op(l, OP_ADD);
    emit_set(l, idx);

    emit_op(l, OP_JUMP);
    emit_u32(l, loop);
    patch_u32(l, exit, l->chunk->count);
    loop_finish(l);

    l_scope_pop(l, &scope);
}

static void compile_map_for(L *l, AstNode *n) {
    Scope scope;
    l_scope_push(l, &scope);
    loop_push(l);

    StrId map_name = ast_str_add(l->ast, "$map", 4);
    StrId idx_name = ast_str_add(l->ast, "$i", 2);

    compile_expr(l, n->as.for_.iterable);
    Binding *map = l_declare(l, map_name);
    emit_set(l, map);

    emit_op(l, OP_CONST);
    emit_u32(l, add_const(l, value_int(0)));
    Binding *idx = l_declare(l, idx_name);
    emit_set(l, idx);

    Binding *key = l_declare(l, n->as.for_.name);
    Binding *val = l_declare(l, n->as.for_.name2);

    uint32_t loop = l->chunk->count;
    emit_get(l, idx);
    emit_get(l, map);
    emit_op(l, OP_LEN);
    emit_op(l, OP_LT);
    emit_op(l, OP_JUMP_IF_FALSE);
    uint32_t exit = l->chunk->count;
    emit_u32(l, 0);

    emit_get(l, map);
    emit_get(l, idx);
    emit_op(l, OP_MAP_KEY);
    emit_set(l, key);

    emit_get(l, map);
    emit_get(l, idx);
    emit_op(l, OP_MAP_VAL);
    emit_set(l, val);

    compile_block(l, n->as.for_.body);

    loop_set_continue(l, l->chunk->count);
    emit_get(l, idx);
    emit_op(l, OP_CONST);
    emit_u32(l, add_const(l, value_int(1)));
    emit_op(l, OP_ADD);
    emit_set(l, idx);

    emit_op(l, OP_JUMP);
    emit_u32(l, loop);
    patch_u32(l, exit, l->chunk->count);
    loop_finish(l);

    l_scope_pop(l, &scope);
}

void compile_for(L *l, AstNode *n) {
    AstNode *iter = &l->ast->nodes[n->as.for_.iterable];
    if (n->as.for_.has_second) {
        compile_map_for(l, n);
        return;
    }
    if (iter->kind == N_RANGE) {
        compile_range_for(l, n, iter);
    } else {
        compile_list_for(l, n);
    }
}
