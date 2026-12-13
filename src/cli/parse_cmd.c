#include <stdio.h>
#include <stdlib.h>

#include "ast.h"
#include "cli_common.h"
#include "diag.h"
#include "parser.h"

int cli_parse(const char *path) {
    size_t len = 0;
    char *src = cli_read_file(path, &len);
    if (!src) {
        fprintf(stderr, "blow: cannot read %s\n", path);
        return 2;
    }

    Ast ast;
    ast_init(&ast, path);

    DiagList diags;
    diag_list_init(&diags);

    Parser parser;
    parser.ast = &ast;
    parser.diags = &diags;
    parser.max_errors = 20;

    NodeId program = BLOW_NONE;
    bool ok = parser_parse(&parser, src, len, path, &program);

    if (ok && program != BLOW_NONE) {
        ast_dump(&ast, program, stdout);
    }
    cli_print_diags(path, &diags);

    diag_list_free(&diags);
    ast_free(&ast);
    free(src);
    return ok ? 0 : 1;
}
