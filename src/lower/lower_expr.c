#include "lower_internal.h"
void lower_emit_cast(L *l, AstNode *n);
static void emit_get(L *l, Binding *b) {
    emit_op(l, b->global ? OP_GET_GLOBAL : OP_GET_LOCAL);
    emit_u32(l, (uint32_t)b->index);
}
static OpCode bin_op(TokenKind k) {
    switch (k) {
    case TK_PLUS: return OP_ADD;
    case TK_MINUS: return OP_SUB;
    case TK_STAR: return OP_MUL;
    case TK_SLASH: return OP_DIV;
    case TK_PERCENT: return OP_MOD;
    case TK_LT: return OP_LT;
    case TK_LE: return OP_LE;
    case TK_GT: return OP_GT;
    case TK_GE: return OP_GE;
    case TK_EQ_EQ: return OP_EQ;
    case TK_BANG_EQ: return OP_NE;
    case TK_AMP: return OP_BAND;
    case TK_PIPE: return OP_BOR;
    case TK_CARET: return OP_BXOR;
    case TK_SHL: return OP_SHL;
    case TK_SHR: return OP_SHR;
    default: return OP_HALT;
    }
}
void compile_expr(L *l, NodeId id) {
    if (id == BLOW_NONE || id >= l->ast->node_count) {
        return;
    }
    AstNode *n = &l->ast->nodes[id];
    switch (n->kind) {
    case N_INT: {
        uint32_t len = 0;
        const char *s = ast_str(l->ast, n->as.literal.text, &len);
        int64_t v = 0; lower_int_literal(l, n->span, s, len, &v);
        emit_op(l, OP_CONST);
        emit_u32(l, add_const(l, value_int(v)));
        break;
    }
    case N_FLOAT: {
        uint32_t len = 0; const char *s = ast_str(l->ast, n->as.literal.text, &len);
        emit_op(l, OP_CONST);
        emit_u32(l, add_const(l, value_float(lower_float_literal(s, len))));
        break;
    }
    case N_STRING: {
        uint32_t len = 0; const char *s = ast_str(l->ast, n->as.literal.text, &len);
        emit_op(l, OP_CONST);
        emit_u32(l, add_const(l, value_str(s, len)));
        break;
    }
    case N_BOOL:
        emit_op(l, n->as.literal.boolean ? OP_TRUE : OP_FALSE);
        break;
    case N_NIL:
        emit_op(l, OP_NIL);
        break;
    case N_IDENT: {
        Binding *b = l_lookup(l, n->as.ident.name);
        if (b) {
            if (!lower_emit_ident(l, b, n)) emit_get(l, b);
            break;
        }
        if (lower_emit_order(l, n)) break;
        if (lower_function_value(l, n->as.ident.name)) break;
        char nb[64];
        lower_name_buf(l, n->as.ident.name, nb, sizeof(nb));
        diag_l(l, "E0201", n->span, "undefined name `%s`", nb);
        emit_op(l, OP_NIL);
        break;
    }
    case N_FUNC: compile_lambda(l, n); break;
    case N_UNARY: {
        TokenKind op = (TokenKind)n->as.unary.op;
        if (op == TK_KW_SPAWN || op == TK_KW_THREAD) {
            compile_worker_expr(l, n, op);
            break;
        }
        compile_expr(l, n->as.unary.operand);
        if (op == TK_MINUS) {
            emit_op(l, OP_NEG);
        } else if (op == TK_BANG) {
            emit_op(l, OP_NOT);
        } else if (op == TK_TILDE) {
            emit_op(l, OP_BNOT);
        } else {
            diag_l(l, "E0400", n->span,
                   "operator not supported by bytecode v0");
        }
        break;
    }
    case N_BINARY: {
        TokenKind op = (TokenKind)n->as.binary.op;
        if (op == TK_AND_AND) {
            compile_expr(l, n->as.binary.lhs);
            emit_op(l, OP_JUMP_IF_FALSE);
            uint32_t lf = l->chunk->count;
            emit_u32(l, 0);
            compile_expr(l, n->as.binary.rhs);
            emit_op(l, OP_JUMP);
            uint32_t le = l->chunk->count;
            emit_u32(l, 0);
            patch_u32(l, lf, l->chunk->count);
            emit_op(l, OP_FALSE);
            patch_u32(l, le, l->chunk->count);
            break;
        }
        if (op == TK_OR_OR) {
            compile_expr(l, n->as.binary.lhs);
            emit_op(l, OP_JUMP_IF_FALSE);
            uint32_t lr = l->chunk->count;
            emit_u32(l, 0);
            emit_op(l, OP_TRUE);
            emit_op(l, OP_JUMP);
            uint32_t le = l->chunk->count;
            emit_u32(l, 0);
            patch_u32(l, lr, l->chunk->count);
            compile_expr(l, n->as.binary.rhs);
            patch_u32(l, le, l->chunk->count);
            break;
        }
        compile_expr(l, n->as.binary.lhs);
        compile_expr(l, n->as.binary.rhs);
        OpCode code = bin_op(op);
        if (code == OP_HALT) {
            diag_l(l, "E0400", n->span,
                   "operator not supported by bytecode v0");
        } else {
            emit_op(l, code);
        }
        break;
    }
    case N_LIST: {
        uint32_t count = n->as.list.items.count;
        for (uint32_t i = 0; i < count; i++) {
            compile_expr(l, l->ast->extra[n->as.list.items.start + i]);
        }
        emit_op(l, OP_LIST);
        emit_u32(l, count);
        break;
    }
    case N_MAP: {
        uint32_t count = n->as.map.entries.count;
        for (uint32_t i = 0; i < count; i++) {
            NodeId eid = l->ast->extra[n->as.map.entries.start + i];
            AstNode *e = &l->ast->nodes[eid];
            compile_expr(l, e->as.map_entry.key);
            compile_expr(l, e->as.map_entry.value);
        }
        emit_op(l, OP_MAP);
        emit_u32(l, count);
        break;
    }
    case N_INDEX:
        compile_expr(l, n->as.index.object);
        compile_expr(l, n->as.index.index);
        emit_op(l, OP_INDEX);
        break;
    case N_CALL:
        compile_call(l, n);
        break;
    case N_MEMBER: {
        AstNode *obj = &l->ast->nodes[n->as.member.object];
        if (obj->kind == N_IDENT &&
            !l_lookup(l, obj->as.ident.name)) {
            int ei = lower_enum_find(l, obj->as.ident.name);
            if (ei >= 0) {
                EnumEntry *e = &l->enums[ei];
                int vi = lower_variant_find(e, n->as.member.name);
                if (vi < 0) {
                    diag_l(l, "E0200", n->span, "enum has no such variant");
                    break;
                }
                if (e->variant_argc[vi] != 0) {
                    diag_l(l, "E0204", n->span,
                           "variant needs a payload");
                    break;
                }
                lower_emit_enum_header(l, e, vi);
                lower_emit_enum_op(l, e, vi, 0);
                break;
            }
        }
        compile_expr(l, n->as.member.object);
        emit_op(l, OP_FIELD_GET);
        emit_u32(l, lower_name_id(l, n->as.member.name));
        break;
    }
    case N_CAST:
        lower_emit_cast(l, n);
        break;
    default:
        diag_l(l, "E0400", n->span,
               "expression not supported by bytecode v0");
        emit_op(l, OP_NIL);
        break;
    }
}
