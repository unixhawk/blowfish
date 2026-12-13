#ifndef BLOW_AST_H
#define BLOW_AST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "blow.h"

#include "ast_kind.h"

typedef uint32_t NodeId;
typedef uint32_t StrId;
typedef uint32_t TypeId;
#define BLOW_NONE UINT32_MAX

typedef struct {
    uint32_t start;
    uint32_t count;
} IdRange;

typedef struct {
    const char *start; /* pointer în sursă, nu e NUL-terminat */
    uint32_t    len;
} BlowStr;

#include "ast_payload.h"
#include "ast_payload_expr.h"

/*
 * AST cu arenă și indici: nodurile stau într-un array contiguu, copiii sunt
 * referiți prin indici, listele prin (start, count) în array-ul „extra”.
 * Fiecare nod are un span; nu există pointeri către părinte.
 */
typedef struct {
    NodeKind     kind;
    BlowfishSpan span;

    union {
        AstProgram    program;
        AstUse        use_;
        AstVar        var;
        AstFunc       func;
        AstParam      param;
        AstArg        arg;
        AstMapEntry   map_entry;
        AstBlock      block;
        AstExprStmt   expr_stmt;
        AstAssign     assign;
        AstReturn     ret;
        AstIf         if_;
        AstWhile      while_;
        AstUnary      unary;
        AstBinary     binary;
        AstCast       cast;
        AstCall       call;
        AstMember     member;
        AstIndex      index;
        AstList       list;
        AstMap        map;
        AstRange      range;
        AstClass      class_;
        AstField      field;
        AstInterface  interface_;
        AstMethodSig  method_sig;
        AstExtern     extern_;
        AstNative     native_;
        AstEnum       enum_;
        AstVariant    variant;
        AstMatch      match;
        AstMatchArm   match_arm;
        AstPatLiteral pat_literal;
        AstPatIdent   pat_ident;
        AstPatVariant pat_variant;
        AstFor        for_;
        AstRepeat     repeat;
        AstWait       wait;
        AstTry        try_;
        AstType       type;
        AstLiteral    literal;
        AstIdent      ident;
    } as;
} AstNode;

typedef struct {
    AstNode *nodes;
    size_t   node_count;
    size_t   node_cap;

    uint32_t *extra;
    size_t    extra_count;
    size_t    extra_cap;

    BlowStr *strings;
    size_t   str_count;
    size_t   str_cap;

    const char *chunk;
} Ast;

void ast_init(Ast *ast, const char *chunk);
void ast_free(Ast *ast);

NodeId   ast_add(Ast *ast, NodeKind kind, BlowfishSpan span);
AstNode *ast_node(Ast *ast, NodeId id);
AstNode *ast_node_mut(Ast *ast, NodeId id);

/* Internează string-urile: același conținut → același id. */
StrId       ast_str_add(Ast *ast, const char *s, uint32_t len);
const char *ast_str(const Ast *ast, StrId id, uint32_t *len);

uint32_t ast_extra_begin(Ast *ast);
void     ast_extra_push(Ast *ast, uint32_t value);
IdRange  ast_extra_end(Ast *ast, uint32_t start);

/* Dump stabil, indendat cu două spații. */
void ast_dump(const Ast *ast, NodeId root, FILE *out);

#endif /* BLOW_AST_H */
