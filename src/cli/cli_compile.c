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

static void collect_native(CliCompiled *c, NodeId program) {
    AstNode *prog = &c->ast.nodes[program];
    size_t total = 0;
    for (uint32_t i = 0; i < prog->as.program.decls.count; i++) {
        NodeId id = c->ast.extra[prog->as.program.decls.start + i];
        AstNode *n = &c->ast.nodes[id];
        if (n->kind == N_NATIVE) {
            uint32_t nlen = 0;
            ast_str(&c->ast, n->as.native_.text, &nlen);
            total += nlen + 2;
        }
    }
    if (total == 0) {
        return;
    }
    char *buf = (char *)malloc(total + 1);
    if (!buf) {
        return;
    }
    size_t at = 0;
    for (uint32_t i = 0; i < prog->as.program.decls.count; i++) {
        NodeId id = c->ast.extra[prog->as.program.decls.start + i];
        AstNode *n = &c->ast.nodes[id];
        if (n->kind != N_NATIVE) {
            continue;
        }
        uint32_t nlen = 0;
        const char *s = ast_str(&c->ast, n->as.native_.text, &nlen);
        memcpy(buf + at, s, nlen);
        at += nlen;
        buf[at++] = '\n';
        buf[at++] = '\n';
    }
    buf[at] = '\0';
    c->native_c = buf;
    c->native_len = at;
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
    c->program = program;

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
    collect_native(c, program);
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
    free(c->native_c);
    memset(c, 0, sizeof(*c));
}
