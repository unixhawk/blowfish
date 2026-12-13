#include "parser_internal.h"
NodeId parse_use(P *p) {
    BlowfishSpan span = p->cur.span;
    advance(p); /* use */

    Vec v;
    memset(&v, 0, sizeof(v));

    for (;;) {
        if (at(p, TK_IDENT)) {
            vec_push(&v, ast_str_add(p->ast, p->cur.start,
                                     (uint32_t)p->cur.len));
            advance(p);
        } else if (at(p, TK_STAR)) {
            vec_push(&v, ast_str_add(p->ast, p->cur.start, 1));
            advance(p);
            break;
        } else {
            diag_here(p, "E0102", p->cur.span,
                      "expected module name, found %s",
                      token_kind_name(p->cur.kind));
            break;
        }
        if (!match(p, TK_COLON_COLON)) {
            break;
        }
    }

    StrId alias = 0;
    bool has_alias = false;
    if (match(p, TK_KW_AS)) {
        alias = expect_ident(p);
        has_alias = true;
    }

    NodeId id = ast_add(p->ast, N_USE, span);
    AstNode *n = ast_node(p->ast, id);
    n->as.use_.path = vec_commit(p, &v);
    n->as.use_.alias = alias;
    n->as.use_.has_alias = has_alias;
    return id;
}

