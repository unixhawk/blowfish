#include <stdio.h>
#include <stdlib.h>

#include "lower_internal.h"

static void emit_local_get(L *l, int slot) {
    emit_op(l, OP_GET_LOCAL);
    emit_u32(l, (uint32_t)slot);
}

static void emit_local_set(L *l, int slot) {
    emit_op(l, OP_SET_LOCAL);
    emit_u32(l, (uint32_t)slot);
}

static bool guard_push(L *l, uint32_t key) {
    for (size_t i = 0; i < l->inl_count; i++) {
        if (l->inl_names[i] == key) {
            return false;
        }
    }
    if (l->inl_count == l->inl_cap) {
        size_t cap = l->inl_cap ? l->inl_cap * 2 : 8;
        uint32_t *p =
            (uint32_t *)realloc(l->inl_names, cap * sizeof(uint32_t));
        if (!p) {
            return false;
        }
        l->inl_names = p;
        l->inl_cap = cap;
    }
    l->inl_names[l->inl_count++] = key;
    return true;
}

bool lower_inline_ast(L *l, AstNode *fn, AstNode *n, uint32_t key) {
    if (!fn || fn->kind != N_FUNC) {
        return false;
    }
    bool block = !fn->as.func.expr_body;
    if (block) {
        if (fn->as.func.body == BLOW_NONE ||
            fn->as.func.body >= l->ast->node_count) {
            return false;
        }
        AstNode *body = &l->ast->nodes[fn->as.func.body];
        if (body->kind != N_BLOCK || body->as.block.stmts.count > 8) {
            return false;
        }
    }
    uint32_t argc = n->as.call.args.count;
    if (argc != fn->as.func.params.count || l->inl_count >= 4 ||
        l->inline_count >= 64) {
        return false;
    }
    if (!guard_push(l, key)) {
        return false;
    }

    Scope scope;
    l_scope_push(l, &scope);

    int *slots = (int *)malloc((argc ? argc : 1) * sizeof(int));
    if (!slots) {
        l_scope_pop(l, &scope);
        l->inl_count--;
        return false;
    }
    l->inline_seq++;

    for (uint32_t i = 0; i < argc; i++) {
        NodeId aid = l->ast->extra[n->as.call.args.start + i];
        compile_expr(l, l->ast->nodes[aid].as.arg.value);
        StrId temp = (StrId)(0x80000000u | (l->synthetic_id++ & 0x7fffffffu));
        Binding *t = l_declare(l, temp);
        slots[i] = t->index;
        emit_local_set(l, slots[i]);
    }

    for (uint32_t i = 0; i < argc; i++) {
        NodeId pid = l->ast->extra[fn->as.func.params.start + i];
        AstNode *pn = &l->ast->nodes[pid];
        Binding *p = l_declare(l, pn->as.param.name);
        emit_local_get(l, slots[i]);
        emit_local_set(l, p->index);
        p->type = pn->as.param.type;
        lower_emit_binding_check(l, p);
    }

    size_t saved_try_base = l->inline_try_base;
    TypeId saved_ret = l->cur_ret;
    l->inline_try_base = l->try_depth;
    l->cur_ret = fn->as.func.has_ret ? fn->as.func.ret : BLOW_NONE;
    if (block) {
        size_t base = l->ret_count;
        l->inline_active++;
        compile_block(l, fn->as.func.body);
        emit_op(l, OP_NIL);
        for (size_t i = base; i < l->ret_count; i++) {
            patch_u32(l, l->ret_jumps[i], l->chunk->count);
        }
        l->ret_count = base;
        l->inline_active--;
    } else {
        compile_expr(l, fn->as.func.body_expr);
        lower_emit_range_check(l, l->cur_ret);
    }
    l->inline_try_base = saved_try_base;
    l->cur_ret = saved_ret;

    l_scope_pop(l, &scope);
    free(slots);
    l->inl_count--;
    l->inline_count++;

    if (getenv("BLOW_INLINE_TRACE")) {
        char nb[64];
        lower_name_buf(l, fn->as.func.name, nb, sizeof(nb));
        fprintf(stderr, "[lower] inlined %s\n", nb);
    }
    return true;
}

bool lower_inline_call(L *l, int fi, AstNode *n) {
    FuncEntry *fe = &l->funcs[fi];
    if (fe->node == BLOW_NONE || fe->node >= l->ast->node_count) {
        return false;
    }
    return lower_inline_ast(l, &l->ast->nodes[fe->node], n, fe->name);
}

void compile_return(L *l, AstNode *n) {
    if (n->as.ret.has_value) {
        compile_expr(l, n->as.ret.value);
    } else {
        emit_op(l, OP_NIL);
    }
    lower_emit_range_check(l, l->cur_ret);
    try_pop_to(l, l->inline_active ? l->inline_try_base : 0);
    if (l->inline_active > 0) {
        emit_op(l, OP_JUMP);
        if (l->ret_count == l->ret_cap) {
            size_t cap = l->ret_cap ? l->ret_cap * 2 : 8;
            uint32_t *p =
                (uint32_t *)realloc(l->ret_jumps, cap * sizeof(uint32_t));
            if (!p) {
                abort();
            }
            l->ret_jumps = p;
            l->ret_cap = cap;
        }
        l->ret_jumps[l->ret_count++] = l->chunk->count;
        emit_u32(l, 0);
    } else {
        emit_op(l, OP_RETURN);
    }
}
