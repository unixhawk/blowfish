#ifndef BLOW_NATIVE_EMIT_H
#define BLOW_NATIVE_EMIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ast.h"

typedef struct {
    char  *s;
    size_t n;
    size_t cap;
} NBuf;

typedef enum { NK_VOID, NK_BOOL, NK_INT, NK_FLOAT, NK_STR, NK_SLICE } NumKind;

void nbuff_addf(NBuf *b, const char *fmt, ...);
bool ntype_info(const Ast *ast, TypeId t, NumKind *kind, const char **ctype);
bool ntype_slice_elem(const Ast *ast, TypeId t, uint8_t *elem);
bool nname_of(const Ast *ast, StrId id, char *buf, size_t cap);
void narg_expr(NBuf *b, NumKind kind, const char *ctype, uint32_t index);

#endif /* BLOW_NATIVE_EMIT_H */
