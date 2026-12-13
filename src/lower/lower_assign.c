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
    case TK_AMP_EQ: return OP_BAND;
    case TK_PIPE_EQ: return OP_BOR;
    case TK_CARET_EQ: return OP_BXOR;
    case TK_SHL_EQ: return OP_SHL;
    case TK_SHR_EQ: return OP_SHR;
    default: return OP_HALT;
    }
}

void compile_var(L *l, AstNode *n) {
    compile_expr(l, n->as.var.init);
    Binding *b = l_lookup_local(l->scope, n->as.var.name);
    if (!b) {
        b = l_declare(l, n->as.var.name);
    }
    if (n->as.var.has_type) {
        b->type = n->as.var.type;
        lower_emit_range_check(l, b->type);
    }
    emit_set(l, b);
}

void compile_assign(L *l, AstNode *n) {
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
    if (!b->global && b->depth != l->depth) {
        diag_l(l, "E0400", target->span,
               "cannot assign to a captured variable");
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
    lower_emit_range_check(l, b->type);
    emit_set(l, b);
}
