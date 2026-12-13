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

    /* Nivelul de paranteze rotunde și pătrate. Cât timp e > 0, newline-urile
     * nu termină statement-uri (liste și apeluri pot fi scrise pe mai multe
     * linii). Acoladele nu suprimă newline-ul. */
    int paren_depth;

    TokenKind last_kind;
    int       after_newline;

    /* 0 = normal, 1 = am văzut `native`, 2 = am văzut `native c`. */
    int native_state;

    int          failed;
    BlowfishError error;
    char          msg[256];
} Lexer;

void  lexer_init(Lexer *lx, const char *src, size_t len, const char *chunk);
Token lexer_next(Lexer *lx);

#endif /* BLOW_LEXER_H */
