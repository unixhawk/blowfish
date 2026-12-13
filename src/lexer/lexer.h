#ifndef BLOW_LEXER_H
#define BLOW_LEXER_H

#include <stddef.h>
#include <stdint.h>

#include "blow.h"
#include "token.h"

#define LEX_MAX_DELIMS 128

typedef struct {
    const char *src;
    size_t      len;
    size_t      pos;

    uint32_t line;
    uint32_t col;

    const char *chunk;

    /* Innermost open delimiter. Newlines do not end statements inside
     * `(...)` and `[...]`, but remain meaningful inside `{...}` so a lambda
     * can be passed as a multi-line call argument. */
    char delims[LEX_MAX_DELIMS];
    int  delim_depth;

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
