#ifndef BLOW_AOT_H
#define BLOW_AOT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "ast.h"
#include "token.h"
#include "diag.h"

typedef enum {
    AOT_INT,
    AOT_BOOL,
    AOT_FLOAT,
    AOT_STRING,
    AOT_VOID,
    AOT_BAD
} AotType;

typedef struct {
    StrId    name;
    char     cname[32];
    AotType  type;
} AotSym;

typedef struct {
    Ast       *ast;
    DiagList  *diags;
    FILE      *out;
    AotSym    *syms;
    size_t     nsyms;
    size_t     csyms;
    uint32_t   vcounter;
    NodeId     funcs[64];
    char       fname[64][16];
    AotType    fret[64];
    uint32_t   nfuncs;
    int        errors;
} Aot;

bool aot_emit(Ast *ast, NodeId program, FILE *out, DiagList *diags);

AotType aot_type(Aot *a, TypeId t);
const char *aot_ctype(AotType t);
AotSym *aot_find(Aot *a, StrId name);
AotSym *aot_declare(Aot *a, StrId name, AotType type);
size_t aot_mark(Aot *a);
void aot_restore(Aot *a, size_t mark);
int aot_find_func(Aot *a, StrId name);
void aot_error(Aot *a, BlowfishSpan span, const char *msg);

bool aot_expr(Aot *a, NodeId id, AotType *type);
AotType aot_infer(Aot *a, NodeId id, bool *ok);
bool aot_builtin_call(Aot *a, AstNode *n, AotType *type, bool *handled);
bool aot_string_binary(Aot *a, AstNode *n, TokenKind op, AotType l, AotType r,
                       AotType *type, bool *handled);
bool aot_stmt(Aot *a, NodeId id);
bool aot_block(Aot *a, NodeId id);
bool aot_for(Aot *a, AstNode *n);
bool aot_repeat(Aot *a, AstNode *n);
bool aot_match(Aot *a, AstNode *n);

#endif /* BLOW_AOT_H */
