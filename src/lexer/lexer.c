#include <string.h>

#include "lexer_internal.h"

void lexer_init(Lexer *lx, const char *src, size_t len, const char *chunk) {
    memset(lx, 0, sizeof(*lx));
    lx->src = src;
    lx->len = len;
    lx->pos = 0;
    lx->line = 1;
    lx->col = 1;
    lx->chunk = chunk;
    lx->last_kind = TK_EOF;
    lx->after_newline = 1;
}

Token lexer_next(Lexer *lx) {
    for (;;) {
        while (lx->pos < lx->len) {
            char c = lx->src[lx->pos];
            if (c == ' ' || c == '\t' || c == '\r') {
                adv(lx);
            } else {
                break;
            }
        }

        if (lx->pos >= lx->len) {
            return emit(lx, mk(lx, TK_EOF, lx->pos, 0, lx->line, lx->col));
        }

        char c = lx->src[lx->pos];

        if (c == '/' && peek(lx, 1) == '/') {
            while (lx->pos < lx->len && lx->src[lx->pos] != '\n') {
                adv(lx);
            }
            continue;
        }

        if (c == '/' && peek(lx, 1) == '*') {
            uint32_t line = lx->line;
            uint32_t col = lx->col;
            size_t start = lx->pos;
            adv(lx);
            adv(lx);
            int closed = 0;
            while (lx->pos < lx->len) {
                if (peek(lx, 0) == '*' && peek(lx, 1) == '/') {
                    adv(lx);
                    adv(lx);
                    closed = 1;
                    break;
                }
                adv(lx);
            }
            if (!closed) {
                return err(lx, "E0110", "unterminated block comment", line, col,
                           start);
            }
            continue;
        }

        if (c == '\n') {
            uint32_t line = lx->line;
            uint32_t col = lx->col;
            size_t start = lx->pos;
            adv(lx);
            for (;;) {
                char d = peek(lx, 0);
                if (d == ' ' || d == '\t' || d == '\r' || d == '\n') {
                    adv(lx);
                } else {
                    break;
                }
            }
            if (!lx->after_newline &&
                (lx->paren_depth == 0 || lx->brace_depth > 0) &&
                token_ends_statement(lx->last_kind)) {
                return emit(lx, mk(lx, TK_NEWLINE, start, 1, line, col));
            }
            continue;
        }

        if (lx->native_state == 2) {
            if (c == '{') {
                lx->native_state = 0;
                return scan_raw_c(lx);
            }
            lx->native_state = 0;
        }

        if (is_ident_start((unsigned char)c)) {
            size_t start = lx->pos;
            uint32_t line = lx->line;
            uint32_t col = lx->col;
            while (lx->pos < lx->len &&
                   is_ident_cont((unsigned char)lx->src[lx->pos])) {
                adv(lx);
            }
            size_t len = lx->pos - start;
            TokenKind kind = lookup_keyword(lx->src + start, len);

            if (kind == TK_KW_NATIVE) {
                lx->native_state = 1;
            } else if (kind == TK_IDENT && lx->native_state == 1 && len == 1 &&
                       lx->src[start] == 'c') {
                lx->native_state = 2;
            } else {
                lx->native_state = 0;
            }

            return emit(lx, mk(lx, kind, start, len, line, col));
        }

        if (is_digit((unsigned char)c)) {
            lx->native_state = 0;
            return scan_number(lx);
        }

        if (c == '"') {
            lx->native_state = 0;
            return scan_string(lx);
        }

        lx->native_state = 0;
        return lex_operator(lx);
    }
}
