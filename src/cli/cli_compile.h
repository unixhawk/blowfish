#ifndef BLOW_CLI_COMPILE_H
#define BLOW_CLI_COMPILE_H

#include <stddef.h>
#include <stdint.h>

#include "ast.h"
#include "bytecode.h"
#include "diag.h"

typedef struct {
    Ast       ast;
    DiagList  diags;
    Program   prog;
    char     *src;
    char     *native_c;
    size_t    native_len;
    NodeId    program;
} CliCompiled;

/* 0 = success, 1 = compilation errors, 2 = read error. */
int  cli_compile(const char *path, CliCompiled *c);
int  cli_compile_buffer(const char *name, const char *src, size_t len,
                        CliCompiled *c);
int  cli_compile_buffer_hosts(const char *name, const char *src, size_t len,
                              const char *const *host_names,
                              const uint32_t *host_arities,
                              size_t host_count, CliCompiled *c);
void cli_compiled_free(CliCompiled *c);

#endif /* BLOW_CLI_COMPILE_H */
