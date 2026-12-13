#ifndef BLOW_VERIFY_H
#define BLOW_VERIFY_H

#include <stdbool.h>

#include "ast.h"
#include "diag.h"

typedef struct {
    Ast      *ast;
    DiagList *diags;
    int       max_errors;
} Verifier;

/* Întoarce true dacă nu au fost erori. */
bool verify_program(Verifier *v, NodeId program);

#endif /* BLOW_VERIFY_H */
