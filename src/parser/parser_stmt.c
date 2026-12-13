#include "parser_internal.h"
bool is_assign_op(TokenKind k) {
    switch (k) {
    case TK_ASSIGN:
    case TK_PLUS_EQ:
    case TK_MINUS_EQ:
    case TK_STAR_EQ:
    case TK_SLASH_EQ:
    case TK_PERCENT_EQ:
    case TK_AMP_EQ:
    case TK_PIPE_EQ:
    case TK_CARET_EQ:
    case TK_SHL_EQ:
    case TK_SHR_EQ:
    case TK_QUESTION_QUESTION_EQ:
        return true;
    default:
        return false;
    }
}

bool is_lvalue(P *p, NodeId id) {
    if (id == BLOW_NONE || id >= p->ast->node_count) {
        return false;
    }
    NodeKind k = p->ast->nodes[id].kind;
    return k == N_IDENT || k == N_MEMBER || k == N_INDEX;
}

NodeId empty_block(P *p, BlowfishSpan span) {
    NodeId id = ast_add(p->ast, N_BLOCK, span);
    ast_node(p->ast, id)->as.block.stmts =
        ast_extra_end(p->ast, ast_extra_begin(p->ast));
    return id;
}

static NodeId parse_block_inner(P *p) {
    BlowfishSpan span = p->cur.span;

    if (!expect(p, TK_LBRACE, "E0102", "`{`")) {
        return empty_block(p, span);
    }

    Vec v;
    memset(&v, 0, sizeof(v));
    skip_newlines(p);

    while (!at(p, TK_RBRACE) && !at(p, TK_EOF) && !p->aborted) {
        size_t offset = p->cur.span.offset;
        NodeId s = is_decl_keyword(p->cur.kind) ? parse_decl(p) : parse_stmt(p);
        vec_push(&v, s);
        finish_item(p);
        skip_newlines(p);
        if (p->cur.span.offset == offset && !at(p, TK_EOF) &&
            !at(p, TK_RBRACE)) {
            advance(p);
        }
    }

    expect(p, TK_RBRACE, "E0102", "`}`");

    NodeId id = ast_add(p->ast, N_BLOCK, span);
    ast_node(p->ast, id)->as.block.stmts = vec_commit(p, &v);
    return id;
}

NodeId parse_block(P *p) {
    BlowfishSpan span = p->cur.span;
    if (!enter_depth(p)) {
        return empty_block(p, span);
    }
    NodeId id = parse_block_inner(p);
    leave_depth(p);
    return id;
}

NodeId parse_return(P *p) {
    BlowfishSpan span = p->cur.span;
    advance(p);

    bool has_value = false;
    NodeId value = BLOW_NONE;
    if (!at(p, TK_NEWLINE) && !at(p, TK_RBRACE) && !at(p, TK_EOF) &&
        !at(p, TK_EOF)) {
        value = parse_expr(p);
        has_value = true;
    }

    NodeId id = ast_add(p->ast, N_RETURN, span);
    AstNode *n = ast_node(p->ast, id);
    n->as.ret.has_value = has_value;
    n->as.ret.value = value;
    return id;
}

NodeId parse_expr_stmt(P *p) {
    BlowfishSpan span = p->cur.span;
    NodeId expr = parse_expr(p);

    if (is_assign_op(p->cur.kind)) {
        uint16_t op = (uint16_t)p->cur.kind;
        if (!is_lvalue(p, expr)) {
            diag_here(p, "E0104", span,
                      "invalid assignment target");
        }
        advance(p);
        NodeId value = parse_expr(p);
        NodeId id = ast_add(p->ast, N_ASSIGN, span);
        AstNode *n = ast_node(p->ast, id);
        n->as.assign.target = expr;
        n->as.assign.op = op;
        n->as.assign.value = value;
        return id;
    }

    NodeId id = ast_add(p->ast, N_EXPR_STMT, span);
    ast_node(p->ast, id)->as.expr_stmt.expr = expr;
    return id;
}

NodeId parse_stmt(P *p) {
    switch (p->cur.kind) {
    case TK_LBRACE:
        return parse_block(p);
    case TK_KW_IF:
        return parse_if(p);
    case TK_KW_WHILE:
        return parse_while(p);
    case TK_KW_FOR:
        return parse_for(p);
    case TK_KW_REPEAT:
        return parse_repeat(p);
    case TK_KW_WAIT:
        return parse_wait(p);
    case TK_KW_MATCH:
        return parse_match(p);
    case TK_KW_TRY:
        return parse_try(p);
    case TK_KW_RAW:
        return parse_raw(p);
    case TK_KW_RETURN:
        return parse_return(p);
    case TK_KW_THROW: {
        BlowfishSpan span = p->cur.span;
        advance(p);
        NodeId value = parse_expr(p);
        NodeId id = ast_add(p->ast, N_THROW, span);
        ast_node(p->ast, id)->as.throw_.value = value;
        return id;
    }
    case TK_KW_BREAK: {
        BlowfishSpan span = p->cur.span;
        advance(p);
        return ast_add(p->ast, N_BREAK, span);
    }
    case TK_KW_CONTINUE: {
        BlowfishSpan span = p->cur.span;
        advance(p);
        return ast_add(p->ast, N_CONTINUE, span);
    }
    default:
        return parse_expr_stmt(p);
    }
}

/* ────────────────────────── declarations ───────────────────────── */

