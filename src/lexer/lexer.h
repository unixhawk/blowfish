#ifndef BLOW_LEXER_H
#define BLOW_LEXER_H

#include <stddef.h>
#include <stdint.h>

#include "blow.h"
#include "token.h"

typedef struct {
    const char *src;
    size_t      len;
    size_t      pos;

    uint32_t line;
    uint32_t col;

    const char *chunk;

    /* Depth of round and square brackets. While > 0, newlines
     * do not end statements (lists and calls can be written across multiple
     * lines). Inside braces newlines are meaningful again, so lambdas can be
     * passed as multi-line call arguments. */
    int paren_depth;
    int brace_depth;

    TokenKind last_kind;
    int       after_newline;

    /* 0 = normal, 1 = saw `native`, 2 = saw `native c`. */
    int native_state;

    int          failed;
    BlowfishError error;
    char          msg[256];
} Lexer;

void  lexer_init(Lexer *lx, const char *src, size_t len, const char *chunk);
Token lexer_next(Lexer *lx);

#endif /* BLOW_LEXER_H */
