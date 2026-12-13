#include "parser_internal.h"
static NodeId parse_if_inner(P *p) {
    BlowfishSpan span = p->cur.span;
    advance(p); /* if */

    NodeId cond = parse_expr(p);
    NodeId then_block = parse_block(p);

    bool has_else = false;
    NodeId else_stmt = BLOW_NONE;
    if (match(p, TK_KW_ELSE)) {
        has_else = true;
        if (at(p, TK_KW_IF)) {
            else_stmt = parse_if(p);
        } else {
            else_stmt = parse_block(p);
        }
    }

    NodeId id = ast_add(p->ast, N_IF, span);
    AstNode *n = ast_node(p->ast, id);
    n->as.if_.cond = cond;
    n->as.if_.then_block = then_block;
    n->as.if_.has_else = has_else;
    n->as.if_.else_stmt = else_stmt;
    return id;
}

NodeId parse_if(P *p) {
    if (!enter_depth(p)) {
        return ast_add(p->ast, N_ERROR, p->cur.span);
    }
    NodeId id = parse_if_inner(p);
    leave_depth(p);
    return id;
}

NodeId parse_while(P *p) {
    BlowfishSpan span = p->cur.span;
    advance(p);
    NodeId cond = parse_expr(p);
    NodeId body = parse_block(p);

    NodeId id = ast_add(p->ast, N_WHILE, span);
    AstNode *n = ast_node(p->ast, id);
    n->as.while_.cond = cond;
    n->as.while_.body = body;
    return id;
}

NodeId parse_for(P *p) {
    BlowfishSpan span = p->cur.span;
    advance(p); /* for */

    StrId name = expect_ident(p);
    StrId name2 = 0;
    bool has_second = false;
    if (match(p, TK_COMMA)) {
        name2 = expect_ident(p);
        has_second = true;
    }

    expect(p, TK_KW_IN, "E0102", "`in`");
    NodeId iterable = parse_expr(p);
    NodeId body = parse_block(p);

    NodeId id = ast_add(p->ast, N_FOR, span);
    AstNode *n = ast_node(p->ast, id);
    n->as.for_.name = name;
    n->as.for_.name2 = name2;
    n->as.for_.has_second = has_second;
    n->as.for_.iterable = iterable;
    n->as.for_.body = body;
    return id;
}

NodeId parse_repeat(P *p) {
    BlowfishSpan span = p->cur.span;
    advance(p); /* repeat */
    NodeId body = parse_block(p);
    expect(p, TK_KW_UNTIL, "E0102", "`until`");
    NodeId cond = parse_expr(p);

    NodeId id = ast_add(p->ast, N_REPEAT, span);
    AstNode *n = ast_node(p->ast, id);
    n->as.repeat.body = body;
    n->as.repeat.cond = cond;
    return id;
}

NodeId parse_wait(P *p) {
    BlowfishSpan span = p->cur.span;
    advance(p); /* wait */
    expect(p, TK_KW_UNTIL, "E0102", "`until`");
    NodeId cond = parse_expr(p);

    NodeId id = ast_add(p->ast, N_WAIT, span);
    ast_node(p->ast, id)->as.wait.cond = cond;
    return id;
}

NodeId parse_raw(P *p) {
    BlowfishSpan span = p->cur.span;
    advance(p); /* raw */
    NodeId body = parse_block(p);
    NodeId id = ast_add(p->ast, N_RAW, span);
    ast_node(p->ast, id)->as.raw_.body = body;
    return id;
}

NodeId parse_try(P *p) {
    BlowfishSpan span = p->cur.span;
    advance(p); /* try */
    NodeId body = parse_block(p);
    expect(p, TK_KW_CATCH, "E0102", "`catch`");
    StrId catch_name = expect_ident(p);
    NodeId catch_body = parse_block(p);

    NodeId id = ast_add(p->ast, N_TRY, span);
    AstNode *n = ast_node(p->ast, id);
    n->as.try_.body = body;
    n->as.try_.catch_name = catch_name;
    n->as.try_.catch_body = catch_body;
    return id;
}

