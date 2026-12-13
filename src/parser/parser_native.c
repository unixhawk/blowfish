#include "parser_internal.h"
NodeId parse_extern(P *p) {
    BlowfishSpan span = p->cur.span;
    advance(p); /* extern */

    if (!at(p, TK_KW_FUNC) && !at(p, TK_KW_FN)) {
        diag_here(p, "E0102", p->cur.span,
                  "expected `func` after `extern`, found %s",
                  token_kind_name(p->cur.kind));
    } else {
        advance(p);
    }

    StrId name = expect_ident(p);
    IdRange params = parse_params(p);

    TypeId ret = BLOW_NONE;
    bool has_ret = false;
    if (match(p, TK_COLON)) {
        ret = parse_type(p);
        has_ret = true;
    }

    NodeId id = ast_add(p->ast, N_EXTERN, span);
    AstNode *n = ast_node(p->ast, id);
    n->as.extern_.name = name;
    n->as.extern_.params = params;
    n->as.extern_.ret = ret;
    n->as.extern_.has_ret = has_ret;
    return id;
}

NodeId parse_native(P *p) {
    BlowfishSpan span = p->cur.span;
    advance(p); /* native */

    if (!at(p, TK_IDENT)) {
        diag_here(p, "E0102", p->cur.span,
                  "expected `c` after `native`, found %s",
                  token_kind_name(p->cur.kind));
        return ast_add(p->ast, N_ERROR, span);
    }

    StrId word = ast_str_add(p->ast, p->cur.start, (uint32_t)p->cur.len);
    if (!str_is(p, word, "c")) {
        diag_here(p, "E0102", p->cur.span, "expected `c` after `native`");
    }
    advance(p);

    if (!at(p, TK_RAW_C)) {
        diag_here(p, "E0102", p->cur.span,
                  "expected `{` for native block, found %s",
                  token_kind_name(p->cur.kind));
        return ast_add(p->ast, N_ERROR, span);
    }

    StrId text = ast_str_add(p->ast, p->cur.start, (uint32_t)p->cur.len);
    advance(p);

    NodeId id = ast_add(p->ast, N_NATIVE, span);
    ast_node(p->ast, id)->as.native_.text = text;
    return id;
}

