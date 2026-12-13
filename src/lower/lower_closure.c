#include <stdlib.h>
#include <string.h>

#include "lower_internal.h"

static uint32_t caps_add(Caps *c, uint32_t slot) {
    for (uint32_t i = 0; i < c->count; i++) {
        if (c->slots[i] == slot) {
            return i;
        }
    }
    if (c->count == c->cap) {
        uint32_t cap = c->cap ? c->cap * 2 : 4;
        uint32_t *p = (uint32_t *)realloc(c->slots, cap * sizeof(uint32_t));
        if (!p) {
            abort();
        }
        c->slots = p;
        c->cap = cap;
    }
    c->slots[c->count] = slot;
    return c->count++;
}

bool lower_emit_ident(L *l, Binding *b, AstNode *n) {
    if (b->global || b->depth == l->depth) {
        return false;
    }
    if (!l->caps || b->depth + 1 != l->depth) {
        char nb[64];
        lower_name_buf(l, n->as.ident.name, nb, sizeof(nb));
        diag_l(l, "E0400", n->span,
               "nested closures cannot capture `%s`", nb);
        emit_op(l, OP_NIL);
        return true;
    }
    uint32_t idx = caps_add(l->caps, (uint32_t)b->index);
    emit_op(l, OP_GET_CAPTURE);
    emit_u32(l, idx);
    return true;
}

bool lower_function_value(L *l, StrId name) {
    int fi = func_find(l, name);
    if (fi < 0) {
        return false;
    }
    if (l->funcs[fi].external) {
        char nb[64];
        NodeId nid = l->funcs[fi].node;
        BlowfishSpan span =
            nid < l->ast->node_count ? l->ast->nodes[nid].span
                                     : (BlowfishSpan){0};
        lower_name_buf(l, name, nb, sizeof(nb));
        diag_l(l, "E0400", span,
               "extern function `%s` cannot be used as a value", nb);
        emit_op(l, OP_NIL);
        return true;
    }
    emit_op(l, OP_CLOSURE);
    emit_u32(l, l->funcs[fi].chunk);
    emit_u32(l, 0);
    return true;
}

bool lower_lock_call(L *l, AstNode *n, AstNode *member) {
    if (!lower_name_is(l, member->as.member.name, "lock")) {
        return false;
    }
    if (n->as.call.args.count != 1) {
        diag_l(l, "E0204", n->span, "`lock` expects one argument");
        return true;
    }
    compile_expr(l, member->as.member.object);
    for (uint32_t i = 0; i < n->as.call.args.count; i++) {
        NodeId aid = l->ast->extra[n->as.call.args.start + i];
        compile_expr(l, l->ast->nodes[aid].as.arg.value);
    }
    emit_op(l, OP_LOCK_BEGIN);
    emit_op(l, OP_LOCK_END);
    return true;
}

void lower_value_call(L *l, AstNode *n, NodeId callee, uint32_t argc) {
    compile_expr(l, callee);
    for (uint32_t i = 0; i < n->as.call.args.count; i++) {
        NodeId aid = l->ast->extra[n->as.call.args.start + i];
        compile_expr(l, l->ast->nodes[aid].as.arg.value);
    }
    emit_op(l, OP_CALL_VALUE);
    emit_u32(l, argc);
}

bool compile_lambda(L *l, AstNode *n) {
    Caps caps;
    memset(&caps, 0, sizeof(caps));

    uint32_t saved_index = (uint32_t)(l->chunk - l->prog->chunks);
    uint32_t chunk = program_new_chunk(l->prog);
    int saved_locals = l->locals;
    TypeId saved_ret = l->cur_ret;
    uint32_t saved_depth = l->depth;
    Caps *saved_caps = l->caps;
    size_t saved_try = l->try_depth;
    size_t saved_loops = l->loop_count;
    size_t saved_inline = l->inline_active;
    bool saved_top = l->top_level;

    Chunk *c = program_chunk(l->prog, chunk);
    l->chunk = c;
    l->locals = 0;
    c->arity = (int)n->as.func.params.count;
    l->depth = saved_depth + 1;
    l->caps = &caps;
    l->cur_ret = n->as.func.has_ret ? n->as.func.ret : BLOW_NONE;
    l->try_depth = 0;
    l->loop_count = 0;
    l->inline_active = 0;
    l->top_level = false;

    Scope scope;
    l_scope_push(l, &scope);
    for (uint32_t i = 0; i < n->as.func.params.count; i++) {
        NodeId pid = l->ast->extra[n->as.func.params.start + i];
        AstNode *p = &l->ast->nodes[pid];
        Binding *b = l_declare(l, p->as.param.name);
        b->type = p->as.param.type;
        lower_emit_binding_check(l, b);
    }

    compile_block(l, n->as.func.body);
    emit_op(l, OP_NIL);
    emit_op(l, OP_RETURN);
    program_chunk(l->prog, chunk)->local_count = l->locals;
    l_scope_pop(l, &scope);

    l->chunk = program_chunk(l->prog, saved_index);
    l->locals = saved_locals;
    l->cur_ret = saved_ret;
    l->depth = saved_depth;
    l->caps = saved_caps;
    l->try_depth = saved_try;
    l->loop_count = saved_loops;
    l->inline_active = saved_inline;
    l->top_level = saved_top;

    emit_op(l, OP_CLOSURE);
    emit_u32(l, chunk);
    emit_u32(l, caps.count);
    for (uint32_t i = 0; i < caps.count; i++) {
        emit_u32(l, caps.slots[i]);
    }
    free(caps.slots);
    return true;
}
