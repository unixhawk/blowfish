#include <stdio.h>
#include <stdlib.h>

#include "cli_common.h"
#include "lexer.h"
#include "token.h"

int cli_lex(const char *path) {
    size_t len = 0;
    char *src = cli_read_file(path, &len);
    if (!src) {
        fprintf(stderr, "blow: cannot read %s\n", path);
        return 2;
    }

    Lexer lx;
    lexer_init(&lx, src, len, path);

    int rc = 0;
    for (;;) {
        Token t = lexer_next(&lx);

        printf("%u:%u\t%s\t", t.span.line, t.span.col,
               token_kind_name(t.kind));
        if (t.kind == TK_RAW_C) {
            printf("%zu", t.len);
        } else {
            cli_print_escaped(t.start, t.len);
        }
        putchar('\n');

        if (t.kind == TK_ERROR) {
            fprintf(stderr, "%s:%u:%u: %s: %s\n", path, t.span.line,
                    t.span.col, lx.error.code, lx.error.message);
            rc = 1;
            break;
        }
        if (t.kind == TK_EOF) {
            break;
        }
    }

    free(src);
    return rc;
}
