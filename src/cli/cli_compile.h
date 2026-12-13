#ifndef BLOW_CLI_COMPILE_H
#define BLOW_CLI_COMPILE_H

#include "ast.h"
#include "bytecode.h"
#include "diag.h"

typedef struct {
    Ast       ast;
    DiagList  diags;
    Program   prog;
    char     *src;
} CliCompiled;

/* 0 = succes, 1 = erori de compilare, 2 = eroare de citire. */
int  cli_compile(const char *path, CliCompiled *c);
void cli_compiled_free(CliCompiled *c);

#endif /* BLOW_CLI_COMPILE_H */
