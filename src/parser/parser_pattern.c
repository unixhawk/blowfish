#include "parser_internal.h"
static NodeId parse_pattern_inner(P *p) {
    BlowfishSpan span = p->cur.span;

    if (at(p, TK_IDENT)) {
        StrId name = ast_str_add(p->ast, p->cur.start, (uint32_t)p->cur.len);
        if (str_is(p, name, "_")) {
            advance(p);
            return ast_add(p->ast, N_PAT_WILD, span);
        }
        advance(p);

        if (at(p, TK_LPAREN)) {
            advance(p);
            Vec args;
            memset(&args, 0, sizeof(args));
            if (!at(p, TK_RPAREN)) {
                for (;;) {
                    vec_push(&args, parse_pattern(p));
                    if (!match(p, TK_COMMA)) {
                        break;
                    }
                    if (at(p, TK_RPAREN)) {
                        break;
                    }
                }
            }
            expect(p, TK_RPAREN, "E0102", "`)`");

            NodeId id = ast_add(p->ast, N_PAT_VARIANT, span);
            AstNode *n = ast_node(p->ast, id);
            n->as.pat_variant.name = name;
            n->as.pat_variant.enum_name = BLOW_NONE;
            n->as.pat_variant.args = vec_commit(p, &args);
            return id;
        }

        NodeId id = ast_add(p->ast, N_PAT_IDENT, span);
        ast_node(p->ast, id)->as.pat_ident.name = name;
        ast_node(p->ast, id)->as.pat_ident.enum_name = BLOW_NONE;
        return id;
    }

    if (at(p, TK_INT) || at(p, TK_FLOAT) || at(p, TK_STRING) ||
        at(p, TK_KW_TRUE) || at(p, TK_KW_FALSE) || at(p, TK_KW_NIL)) {
        NodeId literal = parse_primary(p);
        NodeId id = ast_add(p->ast, N_PAT_LITERAL, span);
        ast_node(p->ast, id)->as.pat_literal.literal = literal;
        return id;
    }

    diag_here(p, "E0102", span, "expected pattern, found %s",
              token_kind_name(p->cur.kind));
    return ast_add(p->ast, N_ERROR, span);
}

NodeId parse_pattern(P *p) {
    if (!enter_depth(p)) {
        return ast_add(p->ast, N_ERROR, p->cur.span);
    }
    NodeId id = parse_pattern_inner(p);
    leave_depth(p);
    return id;
}

NodeId parse_match(P *p) {
    BlowfishSpan span = p->cur.span;
    advance(p); /* match */

    NodeId scrutinee = parse_expr(p);
    expect(p, TK_LBRACE, "E0102", "`{`");
    skip_newlines(p);

    Vec arms;
    memset(&arms, 0, sizeof(arms));

    while (!at(p, TK_RBRACE) && !at(p, TK_EOF) && !p->aborted) {
        size_t offset = p->cur.span.offset;
        BlowfishSpan aspan = p->cur.span;
        NodeId pattern = parse_pattern(p);
        NodeId body = parse_block(p);

        NodeId id = ast_add(p->ast, N_MATCH_ARM, aspan);
        AstNode *n = ast_node(p->ast, id);
        n->as.match_arm.pattern = pattern;
        n->as.match_arm.body = body;
        vec_push(&arms, id);

        finish_item(p);
        skip_newlines(p);
        if (p->cur.span.offset == offset && !at(p, TK_RBRACE) &&
            !at(p, TK_EOF)) {
            advance(p);
        }
    }

    expect(p, TK_RBRACE, "E0102", "`}`");

    NodeId id = ast_add(p->ast, N_MATCH, span);
    AstNode *n = ast_node(p->ast, id);
    n->as.match.scrutinee = scrutinee;
    n->as.match.arms = vec_commit(p, &arms);
    return id;
}

