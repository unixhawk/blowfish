#include <string.h>

#include "lower_internal.h"

static void emit_get(L *l, Binding *b) {
    emit_op(l, b->global ? OP_GET_GLOBAL : OP_GET_LOCAL);
    emit_u32(l, (uint32_t)b->index);
}

static void emit_set(L *l, Binding *b) {
    emit_op(l, b->global ? OP_SET_GLOBAL : OP_SET_LOCAL);
    emit_u32(l, (uint32_t)b->index);
}

static OpCode assign_op(TokenKind k) {
    switch (k) {
    case TK_PLUS_EQ: return OP_ADD;
    case TK_MINUS_EQ: return OP_SUB;
    case TK_STAR_EQ: return OP_MUL;
    case TK_SLASH_EQ: return OP_DIV;
    case TK_PERCENT_EQ: return OP_MOD;
    default: return OP_HALT;
    }
}

static void compile_var(L *l, AstNode *n) {
    compile_expr(l, n->as.var.init);
    Binding *b = l_lookup_local(l->scope, n->as.var.name);
    if (!b) {
        b = l_declare(l, n->as.var.name);
    }
    emit_set(l, b);
}

static void compile_assign(L *l, AstNode *n) {
    AstNode *target = &l->ast->nodes[n->as.assign.target];
    if (target->kind == N_INDEX) {
        if ((TokenKind)n->as.assign.op != TK_ASSIGN) {
            diag_l(l, "E0400", n->span,
                   "compound assignment to an index is not supported");
            return;
        }
        compile_expr(l, target->as.index.object);
        compile_expr(l, target->as.index.index);
        compile_expr(l, n->as.assign.value);
        emit_op(l, OP_INDEX_SET);
        return;
    }
    if (target->kind == N_MEMBER) {
        if ((TokenKind)n->as.assign.op != TK_ASSIGN) {
            diag_l(l, "E0400", n->span,
                   "compound assignment to a field is not supported");
            return;
        }
        compile_expr(l, target->as.member.object);
        compile_expr(l, n->as.assign.value);
        emit_op(l, OP_FIELD_SET);
        emit_u32(l, lower_name_id(l, target->as.member.name));
        return;
    }
    if (target->kind != N_IDENT) {
        diag_l(l, "E0400", n->span,
               "assignment target not supported by bytecode v0");
        return;
    }
    Binding *b = l_lookup(l, target->as.ident.name);
    if (!b) {
        diag_l(l, "E0201", target->span, "undefined name");
        return;
    }

    TokenKind op = (TokenKind)n->as.assign.op;
    if (op != TK_ASSIGN) {
        OpCode code = assign_op(op);
        if (code == OP_HALT) {
            diag_l(l, "E0400", n->span,
                   "compound assignment not supported by bytecode v0");
            return;
        }
        emit_get(l, b);
        compile_expr(l, n->as.assign.value);
        emit_op(l, code);
    } else {
        compile_expr(l, n->as.assign.value);
    }
    emit_set(l, b);
}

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
        /* Type declarations exist only for verification, with no code. */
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
        l_declare(l, p->as.param.name);
    }

    if (n->as.func.expr_body) {
        compile_expr(l, n->as.func.body_expr);
    } else {
        compile_block(l, n->as.func.body);
        emit_op(l, OP_NIL);
    }
    emit_op(l, OP_RETURN);

    c->local_count = l->locals;
    l_scope_pop(l, &scope);
}
