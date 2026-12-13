#ifndef BLOW_LEXER_INTERNAL_H
#define BLOW_LEXER_INTERNAL_H

#include <stddef.h>

#include "lexer.h"
#include "token.h"

int  is_ident_start(int c);
int  is_ident_cont(int c);
int  is_digit(int c);
int  is_hex(int c);

void adv(Lexer *lx);
char peek(Lexer *lx, size_t n);

static inline void lex_push(Lexer *lx, char c) {
    if (lx->delim_depth < LEX_MAX_DELIMS) {
        lx->delims[lx->delim_depth++] = c;
    }
}

static inline void lex_pop(Lexer *lx, char open) {
    if (lx->delim_depth > 0 && lx->delims[lx->delim_depth - 1] == open) {
        lx->delim_depth--;
    }
}

static inline char lex_inner(const Lexer *lx) {
    return lx->delim_depth > 0 ? lx->delims[lx->delim_depth - 1] : '\0';
}

Token mk(Lexer *lx, TokenKind kind, size_t start, size_t len, uint32_t line,
         uint32_t col);
Token emit(Lexer *lx, Token t);
Token err(Lexer *lx, const char *code, const char *message, uint32_t line,
          uint32_t col, size_t offset);

TokenKind lookup_keyword(const char *s, size_t n);

Token scan_number(Lexer *lx);
Token scan_string(Lexer *lx);
Token scan_raw_c(Lexer *lx);
Token lex_operator(Lexer *lx);

#endif /* BLOW_LEXER_INTERNAL_H */
