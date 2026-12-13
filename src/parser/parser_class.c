#include "parser_internal.h"
bool str_is(P *p, StrId id, const char *s) {
    uint32_t n = 0;
    const char *t = ast_str(p->ast, id, &n);
    size_t m = strlen(s);
    return n == (uint32_t)m && memcmp(t, s, m) == 0;
}

void parse_annotations(P *p, bool *repr_c, bool *device, bool *is_vol,
                              bool *has_endian, bool *endian_big) {
    while (at(p, TK_AT)) {
        BlowfishSpan span = p->cur.span;
        advance(p);

        if (!at(p, TK_IDENT)) {
            diag_here(p, "E0102", p->cur.span,
                      "expected annotation name, found %s",
                      token_kind_name(p->cur.kind));
            return;
        }

        StrId name = ast_str_add(p->ast, p->cur.start, (uint32_t)p->cur.len);
        advance(p);

        if (str_is(p, name, "repr")) {
            expect(p, TK_LPAREN, "E0102", "`(`");
            if (at(p, TK_IDENT)) {
                StrId arg =
                    ast_str_add(p->ast, p->cur.start, (uint32_t)p->cur.len);
                if (!str_is(p, arg, "C")) {
                    diag_here(p, "E0102", p->cur.span, "expected `C`");
                }
                advance(p);
            } else {
                diag_here(p, "E0102", p->cur.span, "expected `C`");
            }
            expect(p, TK_RPAREN, "E0102", "`)`");
            *repr_c = true;
        } else if (str_is(p, name, "device")) {
            *device = true;
        } else if (str_is(p, name, "volatile")) {
            *is_vol = true;
        } else if (str_is(p, name, "endian")) {
            expect(p, TK_LPAREN, "E0102", "`(`");
            if (at(p, TK_IDENT)) {
                StrId arg =
                    ast_str_add(p->ast, p->cur.start, (uint32_t)p->cur.len);
                if (str_is(p, arg, "big")) {
                    *endian_big = true;
                } else if (str_is(p, arg, "little")) {
                    *endian_big = false;
                } else {
                    diag_here(p, "E0102", p->cur.span,
                              "expected `big` or `little`");
                }
                advance(p);
            } else {
                diag_here(p, "E0102", p->cur.span,
                          "expected `big` or `little`");
            }
            expect(p, TK_RPAREN, "E0102", "`)`");
            *has_endian = true;
        } else {
            uint32_t nlen = 0;
            const char *ntext = ast_str(p->ast, name, &nlen);
            diag_here(p, "E0102", span, "unknown annotation `%.*s`",
                      (int)nlen, ntext);
        }

        skip_newlines(p);
    }
}

NodeId parse_class(P *p, bool repr_c, bool device, bool is_vol,
                          bool has_endian, bool endian_big) {
    BlowfishSpan span = p->cur.span;
    advance(p); /* class */

    StrId name = expect_ident(p);

    Vec ifaces;
    memset(&ifaces, 0, sizeof(ifaces));
    if (match(p, TK_KW_FROM)) {
        for (;;) {
            if (at(p, TK_IDENT)) {
                vec_push(&ifaces, ast_str_add(p->ast, p->cur.start,
                                              (uint32_t)p->cur.len));
                advance(p);
            } else {
                diag_here(p, "E0102", p->cur.span,
                          "expected interface name, found %s",
                          token_kind_name(p->cur.kind));
                break;
            }
            if (!match(p, TK_COMMA)) {
                break;
            }
        }
    }

    expect(p, TK_LBRACE, "E0102", "`{`");
    skip_newlines(p);

    Vec fields;
    Vec methods;
    memset(&fields, 0, sizeof(fields));
    memset(&methods, 0, sizeof(methods));

    while (!at(p, TK_RBRACE) && !at(p, TK_EOF) && !p->aborted) {
        size_t offset = p->cur.span.offset;
        (void)match(p, TK_KW_PUB);

        if (at(p, TK_KW_FUNC) || at(p, TK_KW_FN)) {
            vec_push(&methods, parse_func_decl(p));
        } else if (at(p, TK_IDENT)) {
            BlowfishSpan fspan = p->cur.span;
            StrId fname =
                ast_str_add(p->ast, p->cur.start, (uint32_t)p->cur.len);
            advance(p);
            expect(p, TK_COLON, "E0102", "`:`");
            TypeId type = parse_type(p);

            NodeId id = ast_add(p->ast, N_FIELD, fspan);
            AstNode *n = ast_node(p->ast, id);
            n->as.field.name = fname;
            n->as.field.type = type;
            vec_push(&fields, id);
        } else {
            diag_here(p, "E0102", p->cur.span,
                      "expected field or method, found %s",
                      token_kind_name(p->cur.kind));
            advance(p);
        }

        finish_item(p);
        skip_newlines(p);
        if (p->cur.span.offset == offset && !at(p, TK_RBRACE) &&
            !at(p, TK_EOF)) {
            advance(p);
        }
    }

    expect(p, TK_RBRACE, "E0102", "`}`");

    NodeId id = ast_add(p->ast, N_CLASS, span);
    AstNode *n = ast_node(p->ast, id);
    n->as.class_.name = name;
    n->as.class_.repr_c = repr_c;
    n->as.class_.device = device;
    n->as.class_.is_volatile = is_vol;
    n->as.class_.has_endian = has_endian;
    n->as.class_.endian_big = endian_big;
    n->as.class_.interfaces = vec_commit(p, &ifaces);
    n->as.class_.fields = vec_commit(p, &fields);
    n->as.class_.methods = vec_commit(p, &methods);
    return id;
}

