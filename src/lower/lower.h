#ifndef BLOW_LOWER_H
#define BLOW_LOWER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ast.h"
#include "bytecode.h"
#include "diag.h"

typedef struct {
    Ast      *ast;
    DiagList *diags;
    Program  *prog;
    int       max_errors;

    const char *const *host_names;
    const uint32_t    *host_arities;
    size_t             host_count;
} Lowerer;

/* Compiles the program to bytecode. Returns true if there were no errors. */
bool lower_program(Lowerer *lowerer, NodeId program);

#endif /* BLOW_LOWER_H */
