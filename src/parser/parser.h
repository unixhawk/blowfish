#ifndef BLOW_PARSER_H
#define BLOW_PARSER_H

#include <stdbool.h>
#include <stddef.h>

#include "ast.h"
#include "diag.h"

typedef struct {
    Ast      *ast;
    DiagList *diags;
    int       max_errors; /* 0 → implicit 20 */
} Parser;

/* Întoarce true dacă nu au fost erori. Programul se scrie în *out_program. */
bool parser_parse(Parser *parser, const char *src, size_t len,
                  const char *chunk, NodeId *out_program);

#endif /* BLOW_PARSER_H */
