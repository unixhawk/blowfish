#include <stdio.h>
#include <stdlib.h>

#include "ast.h"
#include "cli_common.h"
#include "diag.h"
#include "parser.h"
#include "verify.h"

int cli_check(const char *path) {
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
    bool parsed = parser_parse(&parser, src, len, path, &program);

    bool verified = false;
    if (parsed) {
        Verifier verifier;
        verifier.ast = &ast;
        verifier.diags = &diags;
        verifier.max_errors = 20;
        verifier.host_names = NULL;
        verifier.host_arities = NULL;
        verifier.host_count = 0;
        verified = verify_program(&verifier, program);
    }

    cli_print_diags(path, &diags);

    diag_list_free(&diags);
    ast_free(&ast);
    free(src);
    return (parsed && verified) ? 0 : 1;
}
