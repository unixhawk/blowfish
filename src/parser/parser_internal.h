#ifndef BLOW_PARSER_INTERNAL_H
#define BLOW_PARSER_INTERNAL_H

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "diag.h"
#include "lexer.h"
#include "parser.h"
#include "token.h"

#define DEFAULT_MAX_ERRORS 20
#define MAX_PARSE_DEPTH 256

typedef struct {
    uint32_t *v;
    size_t    n;
    size_t    cap;
} Vec;

typedef struct {
    Lexer     lx;
    Token     cur;
    Token     nxt;
    bool      has_nxt;

    Ast      *ast;
    DiagList *diags;
    int       errors;
    int       max_errors;
    bool      aborted;

    bool   has_last_error;
    size_t last_error_offset;

    int depth; /* expression/type recursion, capped at MAX_PARSE_DEPTH */
} P;

void   vec_push(Vec *v, uint32_t x);
IdRange vec_commit(P *p, Vec *v);

void   advance(P *p);
Token  peek1(P *p);
bool   enter_depth(P *p);
void   leave_depth(P *p);
bool   at(P *p, TokenKind kind);
bool   match(P *p, TokenKind kind);
void   diag_here(P *p, const char *code, BlowfishSpan span, const char *fmt,
                 ...);
bool   check_lexer_error(P *p);
bool   check_lexer_error_token(P *p, Token t);
bool   expect(P *p, TokenKind kind, const char *code, const char *what);
StrId  expect_ident(P *p);
void   skip_newlines(P *p);
bool   is_decl_keyword(TokenKind k);
bool   is_sync_token(TokenKind k);
void   sync_stmt(P *p);
void   finish_item(P *p);

TypeId make_type(P *p, NodeKind kind, BlowfishSpan span, TypeId inner,
                 StrId name, bool is_volatile);
TypeId parse_type(P *p);

int    bin_prec(TokenKind k);
NodeId make_unary(P *p, BlowfishSpan span, uint16_t op, NodeId operand);
NodeId make_binary(P *p, BlowfishSpan span, uint16_t op, NodeId lhs,
                   NodeId rhs);
IdRange parse_args(P *p);
IdRange parse_layout_args(P *p);
NodeId  parse_list(P *p);
NodeId  make_string_literal(P *p, BlowfishSpan span, StrId text);
NodeId  parse_map(P *p);
NodeId  parse_primary(P *p);
NodeId  parse_postfix(P *p);
NodeId  parse_unary(P *p);
NodeId  parse_cast(P *p);
NodeId  parse_bin(P *p, int min_prec);
NodeId  parse_expr(P *p);

bool   is_assign_op(TokenKind k);
bool   is_lvalue(P *p, NodeId id);
NodeId empty_block(P *p, BlowfishSpan span);
NodeId parse_block(P *p);
NodeId parse_return(P *p);
NodeId parse_expr_stmt(P *p);
NodeId parse_stmt(P *p);
NodeId parse_if(P *p);
NodeId parse_while(P *p);
NodeId parse_for(P *p);
NodeId parse_repeat(P *p);
NodeId parse_wait(P *p);
NodeId parse_try(P *p);
NodeId parse_raw(P *p);
NodeId parse_match(P *p);
NodeId parse_pattern(P *p);

IdRange parse_params(P *p);
NodeId  parse_use(P *p);
NodeId  parse_var_decl(P *p);
NodeId  parse_func_decl(P *p);
NodeId  parse_extern(P *p);
NodeId  parse_native(P *p);
NodeId  parse_decl(P *p);

bool   str_is(P *p, StrId id, const char *s);
void   parse_annotations(P *p, bool *repr_c, bool *device, bool *is_vol,
                         bool *has_endian, bool *endian_big);
NodeId parse_class(P *p, bool repr_c, bool device, bool is_vol,
                   bool has_endian, bool endian_big);
NodeId parse_enum(P *p);
NodeId parse_interface(P *p);

#endif /* BLOW_PARSER_INTERNAL_H */
