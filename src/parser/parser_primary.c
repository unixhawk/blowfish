#include "parser_internal.h"
NodeId parse_list(P *p) {
    BlowfishSpan span = p->cur.span;
    Vec v;
    memset(&v, 0, sizeof(v));

    expect(p, TK_LBRACKET, "E0102", "`[`");
    if (!at(p, TK_RBRACKET)) {
        for (;;) {
            vec_push(&v, parse_expr(p));
            if (!match(p, TK_COMMA)) {
                break;
            }
            if (at(p, TK_RBRACKET)) {
                break;
            }
        }
    }
    expect(p, TK_RBRACKET, "E0102", "`]`");

    NodeId id = ast_add(p->ast, N_LIST, span);
    ast_node(p->ast, id)->as.list.items = vec_commit(p, &v);
    return id;
}

NodeId make_string_literal(P *p, BlowfishSpan span, StrId text) {
    NodeId id = ast_add(p->ast, N_STRING, span);
    ast_node(p->ast, id)->as.literal.text = text;
    return id;
}

NodeId parse_map(P *p) {
    BlowfishSpan span = p->cur.span;
    Vec v;
    memset(&v, 0, sizeof(v));

    expect(p, TK_LBRACE, "E0102", "`{`");
    skip_newlines(p);

    if (!at(p, TK_RBRACE)) {
        for (;;) {
            BlowfishSpan key_span = p->cur.span;
            NodeId key = BLOW_NONE;
            if ((at(p, TK_IDENT) || at(p, TK_KW_SELF)) &&
                peek1(p).kind == TK_COLON) {
                StrId name = ast_str_add(p->ast, p->cur.start,
                                         (uint32_t)p->cur.len);
                advance(p);
                key = make_string_literal(p, key_span, name);
            } else if (at(p, TK_LPAREN)) {
                advance(p);
                key = parse_expr(p);
                expect(p, TK_RPAREN, "E0102", "`)`");
            } else if (at(p, TK_STRING) || at(p, TK_INT) || at(p, TK_FLOAT) ||
                       at(p, TK_KW_TRUE) || at(p, TK_KW_FALSE) ||
                       at(p, TK_KW_NIL)) {
                key = parse_primary(p);
            } else {
                diag_here(p, "E0102", key_span,
                          "expected map key, found %s",
                          token_kind_name(p->cur.kind));
                key = ast_add(p->ast, N_ERROR, key_span);
            }

            expect(p, TK_COLON, "E0102", "`:`");
            NodeId value = parse_expr(p);
            NodeId e = ast_add(p->ast, N_MAP_ENTRY, key_span);
            AstNode *en = ast_node(p->ast, e);
            en->as.map_entry.key = key;
            en->as.map_entry.value = value;
            vec_push(&v, e);

            skip_newlines(p);
            if (!match(p, TK_COMMA)) {
                break;
            }
            skip_newlines(p);
            if (at(p, TK_RBRACE)) {
                break;
            }
        }
    }

    skip_newlines(p);
    expect(p, TK_RBRACE, "E0102", "`}`");

    NodeId id = ast_add(p->ast, N_MAP, span);
    ast_node(p->ast, id)->as.map.entries = vec_commit(p, &v);
    return id;
}

NodeId parse_primary(P *p) {
    BlowfishSpan span = p->cur.span;

    switch (p->cur.kind) {
    case TK_INT:
    case TK_FLOAT:
    case TK_STRING: {
        NodeKind kind = p->cur.kind == TK_INT
                            ? N_INT
                            : (p->cur.kind == TK_FLOAT ? N_FLOAT : N_STRING);
        const char *text = p->cur.start;
        size_t len = p->cur.len;
        StrId id;
        if (p->cur.kind == TK_STRING) {
            if (len >= 2) {
                text++;
                len -= 2;
            }
            id = ast_str_decode(p->ast, text, (uint32_t)len);
        } else {
            id = ast_str_add(p->ast, text, (uint32_t)len);
        }
        advance(p);
        NodeId node = ast_add(p->ast, kind, span);
        ast_node(p->ast, node)->as.literal.text = id;
        return node;
    }
    case TK_KW_TRUE:
    case TK_KW_FALSE: {
        bool value = at(p, TK_KW_TRUE);
        advance(p);
        NodeId id = ast_add(p->ast, N_BOOL, span);
        ast_node(p->ast, id)->as.literal.boolean = value;
        return id;
    }
    case TK_KW_NIL:
        advance(p);
        return ast_add(p->ast, N_NIL, span);
    case TK_IDENT:
    case TK_KW_SELF:
    case TK_KW_CHANNEL:
    case TK_KW_ATOM: {
        StrId name =
            ast_str_add(p->ast, p->cur.start, (uint32_t)p->cur.len);
        advance(p);
        NodeId id = ast_add(p->ast, N_IDENT, span);
        ast_node(p->ast, id)->as.ident.name = name;
        return id;
    }
    case TK_LPAREN: {
        advance(p);
        NodeId e = parse_expr(p);
        expect(p, TK_RPAREN, "E0102", "`)`");
        return e;
    }
    case TK_LBRACKET:
        return parse_list(p);
    case TK_KW_LIST:
    case TK_KW_MAP: {
        StrId name =
            ast_str_add(p->ast, p->cur.start, (uint32_t)p->cur.len);
        advance(p);
        NodeId id = ast_add(p->ast, N_IDENT, span);
        ast_node(p->ast, id)->as.ident.name = name;
        return id;
    }
    case TK_LBRACE:
        return parse_map(p);
    case TK_KW_FUNC:
    case TK_KW_FN: {
        advance(p);
        IdRange params = parse_params(p);
        TypeId ret = BLOW_NONE;
        bool has_ret = false;
        if (match(p, TK_COLON)) {
            ret = parse_type(p);
            has_ret = true;
        }
        NodeId body = BLOW_NONE;
        NodeId body_expr = BLOW_NONE;
        bool expr_body = false;
        if (at(p, TK_LBRACE)) {
            body = parse_block(p);
        } else if (match(p, TK_ASSIGN)) {
            expr_body = true;
            body_expr = parse_expr(p);
        } else {
            diag_here(p, "E0102", p->cur.span,
                      "expected lambda body, found %s",
                      token_kind_name(p->cur.kind));
            return ast_add(p->ast, N_ERROR, span);
        }
        NodeId id = ast_add(p->ast, N_FUNC, span);
        AstNode *n = ast_node(p->ast, id);
        n->as.func.name = ast_str_add(p->ast, "lambda", 6);
        n->as.func.params = params;
        n->as.func.ret = ret;
        n->as.func.has_ret = has_ret;
        n->as.func.body = body;
        n->as.func.body_expr = body_expr;
        n->as.func.expr_body = expr_body;
        return id;
    }
    default:
        diag_here(p, "E0102", span, "expected expression, found %s",
                  token_kind_name(p->cur.kind));
        return ast_add(p->ast, N_ERROR, span);
    }
}

