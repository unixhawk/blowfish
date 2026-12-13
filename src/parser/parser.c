#include "parser_internal.h"
bool parser_parse(Parser *parser, const char *src, size_t len,
                  const char *chunk, NodeId *out_program) {
    P p;
    memset(&p, 0, sizeof(p));
    p.ast = parser->ast;
    p.diags = parser->diags;
    p.max_errors =
        parser->max_errors > 0 ? parser->max_errors : DEFAULT_MAX_ERRORS;

    lexer_init(&p.lx, src, len, chunk);
    p.cur = lexer_next(&p.lx);
    p.has_nxt = false;

    Vec decls;
    memset(&decls, 0, sizeof(decls));

    bool seen_non_use = false;
    skip_newlines(&p);

    while (!at(&p, TK_EOF) && !p.aborted) {
        if (check_lexer_error(&p)) {
            break;
        }

        size_t offset = p.cur.span.offset;
        NodeId d;

        if (at(&p, TK_KW_USE)) {
            if (seen_non_use) {
                diag_here(&p, "E0105", p.cur.span,
                          "`use` declarations must appear before any other "
                          "declaration");
            }
            d = parse_use(&p);
        } else {
            seen_non_use = true;
            d = is_decl_keyword(p.cur.kind) ? parse_decl(&p) : parse_stmt(&p);
        }

        vec_push(&decls, d);
        finish_item(&p);
        skip_newlines(&p);

        if (p.cur.span.offset == offset && !at(&p, TK_EOF)) {
            advance(&p);
        }
    }

    BlowfishSpan span;
    memset(&span, 0, sizeof(span));
    span.line = 1;
    span.col = 1;

    NodeId program = ast_add(p.ast, N_PROGRAM, span);
    ast_node(p.ast, program)->as.program.decls = vec_commit(&p, &decls);

    if (out_program) {
        *out_program = program;
    }
    return p.errors == 0;
}
