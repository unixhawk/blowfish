#ifndef BLOW_VERIFY_H
#define BLOW_VERIFY_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ast.h"
#include "diag.h"

typedef struct {
    Ast      *ast;
    DiagList *diags;
    int       max_errors;

    const char *const *host_names;
    const uint32_t    *host_arities;
    size_t             host_count;
} Verifier;

/* Returns true if there were no errors. */
bool verify_program(Verifier *v, NodeId program);

#endif /* BLOW_VERIFY_H */
