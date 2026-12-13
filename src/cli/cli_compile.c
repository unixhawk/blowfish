#include "cli_compile.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cli_common.h"
#include "lower.h"
#include "opt.h"
#include "parser.h"
#include "verify.h"

int cli_compile(const char *path, CliCompiled *c) {
    memset(c, 0, sizeof(*c));
    program_init(&c->prog);

    size_t len = 0;
    c->src = cli_read_file(path, &len);
    if (!c->src) {
        fprintf(stderr, "blow: cannot read %s\n", path);
        return 2;
    }

    ast_init(&c->ast, path);
    diag_list_init(&c->diags);

    Parser parser;
    parser.ast = &c->ast;
    parser.diags = &c->diags;
    parser.max_errors = 20;

    NodeId program = BLOW_NONE;
    bool parsed = parser_parse(&parser, c->src, len, path, &program);

    bool verified = false;
    if (parsed) {
        Verifier verifier;
        verifier.ast = &c->ast;
        verifier.diags = &c->diags;
        verifier.max_errors = 20;
        verified = verify_program(&verifier, program);
    }

    bool lowered = false;
    if (verified) {
        Lowerer lowerer;
        lowerer.ast = &c->ast;
        lowerer.diags = &c->diags;
        lowerer.prog = &c->prog;
        lowerer.max_errors = 20;
        lowered = lower_program(&lowerer, program);
    }

    if (!parsed || !verified || !lowered) {
        cli_print_diags(path, &c->diags);
        cli_compiled_free(c);
        return 1;
    }

    convolutions_run(&c->prog);
    return 0;
}

void cli_compiled_free(CliCompiled *c) {
    program_free(&c->prog);
    diag_list_free(&c->diags);
    ast_free(&c->ast);
    free(c->src);
    memset(c, 0, sizeof(*c));
}
