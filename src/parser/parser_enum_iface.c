#include "parser_internal.h"
NodeId parse_enum(P *p) {
    BlowfishSpan span = p->cur.span;
    advance(p); /* enum */

    StrId name = expect_ident(p);

    bool has_base = false;
    TypeId base = BLOW_NONE;
    if (match(p, TK_COLON)) {
        base = parse_type(p);
        has_base = true;
    }

    expect(p, TK_LBRACE, "E0102", "`{`");
    skip_newlines(p);

    Vec variants;
    memset(&variants, 0, sizeof(variants));

    while (!at(p, TK_RBRACE) && !at(p, TK_EOF) && !p->aborted) {
        size_t offset = p->cur.span.offset;
        BlowfishSpan vspan = p->cur.span;
        StrId vname = expect_ident(p);

        Vec payload;
        memset(&payload, 0, sizeof(payload));
        bool has_value = false;
        bool has_payload = false;
        NodeId value = BLOW_NONE;

        if (has_base) {
            if (match(p, TK_ASSIGN)) {
                value = parse_expr(p);
                has_value = true;
            }
        } else if (match(p, TK_LPAREN)) {
            has_payload = true;
            if (!at(p, TK_RPAREN)) {
                for (;;) {
                    vec_push(&payload, parse_type(p));
                    if (!match(p, TK_COMMA)) {
                        break;
                    }
                    if (at(p, TK_RPAREN)) {
                        break;
                    }
                }
            }
            expect(p, TK_RPAREN, "E0102", "`)`");
        }

        NodeId id = ast_add(p->ast, N_VARIANT, vspan);
        AstNode *n = ast_node(p->ast, id);
        n->as.variant.name = vname;
        n->as.variant.value = value;
        n->as.variant.has_value = has_value;
        n->as.variant.payload = vec_commit(p, &payload);
        n->as.variant.has_payload = has_payload;
        vec_push(&variants, id);

        finish_item(p);
        skip_newlines(p);
        if (p->cur.span.offset == offset && !at(p, TK_RBRACE) &&
            !at(p, TK_EOF)) {
            advance(p);
        }
    }

    expect(p, TK_RBRACE, "E0102", "`}`");

    NodeId id = ast_add(p->ast, N_ENUM, span);
    AstNode *n = ast_node(p->ast, id);
    n->as.enum_.name = name;
    n->as.enum_.base = base;
    n->as.enum_.has_base = has_base;
    n->as.enum_.variants = vec_commit(p, &variants);
    return id;
}

NodeId parse_interface(P *p) {
    BlowfishSpan span = p->cur.span;
    advance(p); /* interface */

    StrId name = expect_ident(p);
    expect(p, TK_LBRACE, "E0102", "`{`");
    skip_newlines(p);

    Vec methods;
    memset(&methods, 0, sizeof(methods));

    while (!at(p, TK_RBRACE) && !at(p, TK_EOF) && !p->aborted) {
        size_t offset = p->cur.span.offset;

        if (!at(p, TK_KW_FUNC) && !at(p, TK_KW_FN)) {
            diag_here(p, "E0102", p->cur.span,
                      "expected method signature, found %s",
                      token_kind_name(p->cur.kind));
            advance(p);
            sync_stmt(p);
            skip_newlines(p);
            continue;
        }
        advance(p);

        BlowfishSpan mspan = p->cur.span;
        StrId mname = expect_ident(p);
        IdRange params = parse_params(p);

        TypeId ret = BLOW_NONE;
        bool has_ret = false;
        if (match(p, TK_COLON)) {
            ret = parse_type(p);
            has_ret = true;
        }

        NodeId id = ast_add(p->ast, N_METHOD_SIG, mspan);
        AstNode *n = ast_node(p->ast, id);
        n->as.method_sig.name = mname;
        n->as.method_sig.params = params;
        n->as.method_sig.ret = ret;
        n->as.method_sig.has_ret = has_ret;
        vec_push(&methods, id);

        finish_item(p);
        skip_newlines(p);
        if (p->cur.span.offset == offset && !at(p, TK_RBRACE) &&
            !at(p, TK_EOF)) {
            advance(p);
        }
    }

    expect(p, TK_RBRACE, "E0102", "`}`");

    NodeId id = ast_add(p->ast, N_INTERFACE, span);
    AstNode *n = ast_node(p->ast, id);
    n->as.interface_.name = name;
    n->as.interface_.methods = vec_commit(p, &methods);
    return id;
}

