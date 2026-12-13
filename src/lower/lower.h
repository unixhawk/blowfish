#ifndef BLOW_LOWER_H
#define BLOW_LOWER_H

#include <stdbool.h>

#include "ast.h"
#include "bytecode.h"
#include "diag.h"

typedef struct {
    Ast      *ast;
    DiagList *diags;
    Program  *prog;
    int       max_errors;
} Lowerer;

/* Compilează programul în bytecode. Întoarce true dacă nu au fost erori. */
bool lower_program(Lowerer *lowerer, NodeId program);

#endif /* BLOW_LOWER_H */
