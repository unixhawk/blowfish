#include <stdio.h>

#include "lexer_internal.h"

int is_ident_start(int c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

int is_ident_cont(int c) {
    return is_ident_start(c) || (c >= '0' && c <= '9');
}

int is_digit(int c) { return c >= '0' && c <= '9'; }

int is_hex(int c) {
    return is_digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

void adv(Lexer *lx) {
    if (lx->pos >= lx->len) {
        return;
    }
    char c = lx->src[lx->pos++];
    if (c == '\r' && lx->pos < lx->len && lx->src[lx->pos] == '\n') {
        /* CRLF counts as one newline; the LF increments the line. */
        lx->col = 1;
    } else if (c == '\n' || c == '\r') {
        lx->line++;
        lx->col = 1;
    } else {
        lx->col++;
    }
}

char peek(Lexer *lx, size_t n) {
    size_t p = lx->pos + n;
    return p < lx->len ? lx->src[p] : '\0';
}

Token mk(Lexer *lx, TokenKind kind, size_t start, size_t len, uint32_t line,
         uint32_t col) {
    Token t;
    t.kind = kind;
    t.start = lx->src + start;
    t.len = len;
    t.span.offset = (uint32_t)start;
    t.span.length = (uint32_t)len;
    t.span.line = line;
    t.span.col = col;
    return t;
}

Token emit(Lexer *lx, Token t) {
    if (t.kind != TK_ERROR) {
        lx->after_newline = (t.kind == TK_NEWLINE);
        if (t.kind != TK_NEWLINE) {
            lx->last_kind = t.kind;
        }
    }
    return t;
}

Token err(Lexer *lx, const char *code, const char *message, uint32_t line,
          uint32_t col, size_t offset) {
    lx->failed = 1;
    snprintf(lx->msg, sizeof(lx->msg), "%s", message);
    lx->error.code = code;
    lx->error.message = lx->msg;
    lx->error.hint = NULL;
    lx->error.chunk = lx->chunk;
    lx->error.span.line = line;
    lx->error.span.col = col;
    lx->error.span.offset = (uint32_t)offset;
    lx->error.span.length = 1;
    return mk(lx, TK_ERROR, offset, 0, line, col);
}
