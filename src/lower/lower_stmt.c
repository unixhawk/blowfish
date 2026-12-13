#include "lower_internal.h"

void compile_block(L *l, NodeId id) {
    if (id == BLOW_NONE || id >= l->ast->node_count) {
        return;
    }
    AstNode *b = &l->ast->nodes[id];
    if (b->kind != N_BLOCK) {
        compile_stmt(l, id);
        return;
    }
    Scope scope;
    l_scope_push(l, &scope);
    for (uint32_t i = 0; i < b->as.block.stmts.count; i++) {
        compile_stmt(l, l->ast->extra[b->as.block.stmts.start + i]);
    }
    l_scope_pop(l, &scope);
}

void compile_stmt(L *l, NodeId id) {
    if (id == BLOW_NONE || id >= l->ast->node_count) {
        return;
    }
    AstNode *n = &l->ast->nodes[id];

    switch (n->kind) {
    case N_BLOCK:
        compile_block(l, id);
        break;
    case N_VAL:
    case N_VAR:
    case N_CONST:
        compile_var(l, n);
        break;
    case N_FUNC:
        diag_l(l, "E0400", n->span,
               "nested functions are not supported by bytecode v0");
        break;
    case N_CLASS:
    case N_ENUM:
    case N_INTERFACE:
    case N_EXTERN:
    case N_NATIVE:
        /* Declarations exist only for verification, with no code. */
        break;
    case N_EXPR_STMT:
        compile_expr(l, n->as.expr_stmt.expr);
        emit_op(l, OP_POP);
        break;
    case N_ASSIGN:
        compile_assign(l, n);
        break;
    case N_RETURN:
        compile_return(l, n);
        break;
    case N_IF:
        compile_if(l, n);
        break;
    case N_WHILE:
        compile_while(l, n);
        break;
    case N_FOR:
        compile_for(l, n);
        break;
    case N_REPEAT:
        compile_repeat(l, n);
        break;
    case N_WAIT:
        compile_wait(l, n);
        break;
    case N_TRY:
        compile_try(l, n);
        break;
    case N_RAW:
        compile_raw(l, n);
        break;
    case N_THROW:
        compile_expr(l, n->as.throw_.value);
        emit_op(l, OP_THROW);
        break;
    case N_BREAK:
        loop_break(l, n->span);
        break;
    case N_CONTINUE:
        loop_continue(l, n->span);
        break;
    case N_MATCH:
        compile_match(l, n);
        break;
    default:
        diag_l(l, "E0400", n->span,
               "statement not supported by bytecode v0");
        break;
    }
}

void compile_function(L *l, NodeId id) {
    AstNode *n = &l->ast->nodes[id];
    int fi = func_find(l, n->as.func.name);
    if (fi < 0) {
        return;
    }

    Chunk *c = program_chunk(l->prog, l->funcs[fi].chunk);
    l->chunk = c;
    l->locals = 0;
    c->arity = (int)n->as.func.params.count;

    Scope scope;
    l_scope_push(l, &scope);

    for (uint32_t i = 0; i < n->as.func.params.count; i++) {
        NodeId pid = l->ast->extra[n->as.func.params.start + i];
        AstNode *p = &l->ast->nodes[pid];
        Binding *b = l_declare(l, p->as.param.name);
        b->type = p->as.param.type;
        lower_emit_binding_check(l, b);
    }
    l->cur_ret = n->as.func.has_ret ? n->as.func.ret : BLOW_NONE;

    if (n->as.func.expr_body) {
        compile_expr(l, n->as.func.body_expr);
    } else {
        compile_block(l, n->as.func.body);
        emit_op(l, OP_NIL);
    }
    emit_op(l, OP_RETURN);

    program_chunk(l->prog, l->funcs[fi].chunk)->local_count = l->locals;
    l_scope_pop(l, &scope);
}
