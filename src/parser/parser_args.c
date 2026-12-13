#include "parser_internal.h"
IdRange parse_args(P *p) {
    Vec v;
    memset(&v, 0, sizeof(v));

    expect(p, TK_LPAREN, "E0102", "`(`");

    if (!at(p, TK_RPAREN)) {
        for (;;) {
            BlowfishSpan span = p->cur.span;
            StrId name = 0;
            bool has_name = false;

            if (at(p, TK_IDENT) && peek1(p).kind == TK_COLON) {
                name = ast_str_add(p->ast, p->cur.start,
                                   (uint32_t)p->cur.len);
                has_name = true;
                advance(p); /* ident */
                advance(p); /* : */
            }

            NodeId value = parse_expr(p);
            NodeId id = ast_add(p->ast, N_ARG, span);
            AstNode *n = ast_node(p->ast, id);
            n->as.arg.name = name;
            n->as.arg.has_name = has_name;
            n->as.arg.value = value;
            vec_push(&v, id);

            if (!match(p, TK_COMMA)) {
                break;
            }
            if (at(p, TK_RPAREN)) {
                break;
            }
        }
    }

    expect(p, TK_RPAREN, "E0102", "`)`");
    return vec_commit(p, &v);
}

IdRange parse_params(P *p) {
    Vec v;
    memset(&v, 0, sizeof(v));

    expect(p, TK_LPAREN, "E0102", "`(`");

    if (!at(p, TK_RPAREN)) {
        for (;;) {
            BlowfishSpan span = p->cur.span;
            StrId name = expect_ident(p);
            expect(p, TK_COLON, "E0102", "`:`");
            TypeId type = parse_type(p);

            NodeId id = ast_add(p->ast, N_PARAM, span);
            AstNode *n = ast_node(p->ast, id);
            n->as.param.name = name;
            n->as.param.type = type;
            vec_push(&v, id);

            if (!match(p, TK_COMMA)) {
                break;
            }
            if (at(p, TK_RPAREN)) {
                break;
            }
        }
    }

    expect(p, TK_RPAREN, "E0102", "`)`");
    return vec_commit(p, &v);
}

