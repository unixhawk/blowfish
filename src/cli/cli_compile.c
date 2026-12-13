#include "cli_compile.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cli_common.h"
#include "lower.h"
#include "opt.h"
#include "parser.h"
#include "verify.h"

int cli_compile_buffer(const char *name, const char *src, size_t len,
                       CliCompiled *c) {
    return cli_compile_buffer_hosts(name, src, len, NULL, NULL, 0, c);
}

int cli_compile_buffer_hosts(const char *name, const char *src, size_t len,
                             const char *const *host_names,
                             const uint32_t *host_arities,
                             size_t host_count, CliCompiled *c) {
    memset(c, 0, sizeof(*c));
    program_init(&c->prog);

    c->src = (char *)malloc(len + 1);
    if (!c->src) {
        return 2;
    }
    memcpy(c->src, src, len);
    c->src[len] = '\0';

    ast_init(&c->ast, name);
    diag_list_init(&c->diags);

    Parser parser;
    parser.ast = &c->ast;
    parser.diags = &c->diags;
    parser.max_errors = 20;

    NodeId program = BLOW_NONE;
    bool parsed = parser_parse(&parser, c->src, len, name, &program);

    bool verified = false;
    if (parsed) {
        Verifier verifier;
        verifier.ast = &c->ast;
        verifier.diags = &c->diags;
        verifier.max_errors = 20;
        verifier.host_names = host_names;
        verifier.host_arities = host_arities;
        verifier.host_count = host_count;
        verified = verify_program(&verifier, program);
    }

    bool lowered = false;
    if (verified) {
        Lowerer lowerer;
        lowerer.ast = &c->ast;
        lowerer.diags = &c->diags;
        lowerer.prog = &c->prog;
        lowerer.max_errors = 20;
        lowerer.host_names = host_names;
        lowerer.host_arities = host_arities;
        lowerer.host_count = host_count;
        lowered = lower_program(&lowerer, program);
    }

    if (!parsed || !verified || !lowered) {
        return 1;
    }
    convolutions_run(&c->prog);
    return 0;
}

int cli_compile(const char *path, CliCompiled *c) {
    size_t len = 0;
    char *src = cli_read_file(path, &len);
    if (!src) {
        fprintf(stderr, "blow: cannot read %s\n", path);
        return 2;
    }
    int st = cli_compile_buffer(path, src, len, c);
    free(src);
    if (st != 0) {
        cli_print_diags(path, &c->diags);
        cli_compiled_free(c);
    }
    return st;
}

void cli_compiled_free(CliCompiled *c) {
    program_free(&c->prog);
    diag_list_free(&c->diags);
    ast_free(&c->ast);
    free(c->src);
    memset(c, 0, sizeof(*c));
}
