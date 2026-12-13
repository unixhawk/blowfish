#include "lower_internal.h"

void compile_if(L *l, AstNode *n) {
    compile_expr(l, n->as.if_.cond);
    emit_op(l, OP_JUMP_IF_FALSE);
    uint32_t jump_false = l->chunk->count;
    emit_u32(l, 0);

    compile_block(l, n->as.if_.then_block);

    if (n->as.if_.has_else) {
        emit_op(l, OP_JUMP);
        uint32_t jump_end = l->chunk->count;
        emit_u32(l, 0);
        patch_u32(l, jump_false, l->chunk->count);
        compile_stmt(l, n->as.if_.else_stmt);
        patch_u32(l, jump_end, l->chunk->count);
    } else {
        patch_u32(l, jump_false, l->chunk->count);
    }
}

void compile_while(L *l, AstNode *n) {
    loop_push(l);
    uint32_t loop = l->chunk->count;
    loop_set_continue(l, loop);
    compile_expr(l, n->as.while_.cond);
    emit_op(l, OP_JUMP_IF_FALSE);
    uint32_t exit = l->chunk->count;
    emit_u32(l, 0);

    compile_block(l, n->as.while_.body);

    emit_op(l, OP_JUMP);
    emit_u32(l, loop);
    patch_u32(l, exit, l->chunk->count);
    loop_finish(l);
}

/* `wait until cond` compiles to `while !cond { yield() }`: cooperative tasks
 * make progress between checks, and a host without another runnable task
 * simply polls. */
void compile_wait(L *l, AstNode *n) {
    uint32_t loop = l->chunk->count;
    compile_expr(l, n->as.wait.cond);
    emit_op(l, OP_JUMP_IF_FALSE);
    uint32_t wait = l->chunk->count;
    emit_u32(l, 0);
    emit_op(l, OP_JUMP);
    uint32_t end = l->chunk->count;
    emit_u32(l, 0);
    patch_u32(l, wait, l->chunk->count);
    emit_op(l, OP_YIELD);
    emit_op(l, OP_JUMP);
    emit_u32(l, loop);
    patch_u32(l, end, l->chunk->count);
}

void compile_repeat(L *l, AstNode *n) {
    loop_push(l);
    uint32_t start = l->chunk->count;
    compile_block(l, n->as.repeat.body);
    loop_set_continue(l, l->chunk->count);
    compile_expr(l, n->as.repeat.cond);
    emit_op(l, OP_JUMP_IF_FALSE);
    emit_u32(l, start);
    loop_finish(l);
}
