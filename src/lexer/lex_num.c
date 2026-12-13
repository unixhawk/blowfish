#include <string.h>

#include "lexer_internal.h"

/* 0 = no suffix, 1 = integer suffix, 2 = float suffix. */
static int try_suffix(Lexer *lx) {
    static const char *SUFFIXES[] = {"usize", "u64", "u32", "u16", "u8",
                                     "i64",   "i32", "i16", "i8",
                                     "f32",   "f64"};
    size_t count = sizeof(SUFFIXES) / sizeof(SUFFIXES[0]);
    for (size_t i = 0; i < count; i++) {
        size_t n = strlen(SUFFIXES[i]);
        if (lx->pos + n > lx->len) {
            continue;
        }
        if (memcmp(lx->src + lx->pos, SUFFIXES[i], n) != 0) {
            continue;
        }
        char after = (lx->pos + n < lx->len) ? lx->src[lx->pos + n] : '\0';
        if (is_ident_cont((unsigned char)after)) {
            continue;
        }
        for (size_t k = 0; k < n; k++) {
            adv(lx);
        }
        return SUFFIXES[i][0] == 'f' ? 2 : 1;
    }
    return 0;
}

Token scan_number(Lexer *lx) {
    size_t start = lx->pos;
    uint32_t line = lx->line;
    uint32_t col = lx->col;
    int is_float = 0;
    char c = peek(lx, 0);

    if (c == '0' && (peek(lx, 1) == 'x' || peek(lx, 1) == 'X')) {
        adv(lx);
        adv(lx);
        if (!is_hex(peek(lx, 0))) {
            return err(lx, "E0001", "expected hexadecimal digits", line, col,
                       start);
        }
        while (is_hex(peek(lx, 0)) || peek(lx, 0) == '_') {
            adv(lx);
        }
    } else if (c == '0' && (peek(lx, 1) == 'b' || peek(lx, 1) == 'B')) {
        adv(lx);
        adv(lx);
        if (peek(lx, 0) != '0' && peek(lx, 0) != '1') {
            return err(lx, "E0001", "expected binary digits", line, col, start);
        }
        while (peek(lx, 0) == '0' || peek(lx, 0) == '1' || peek(lx, 0) == '_') {
            adv(lx);
        }
    } else if (c == '0' && (peek(lx, 1) == 'o' || peek(lx, 1) == 'O')) {
        adv(lx);
        adv(lx);
        if (!(peek(lx, 0) >= '0' && peek(lx, 0) <= '7')) {
            return err(lx, "E0001", "expected octal digits", line, col, start);
        }
        while ((peek(lx, 0) >= '0' && peek(lx, 0) <= '7') ||
               peek(lx, 0) == '_') {
            adv(lx);
        }
    } else {
        while (is_digit(peek(lx, 0)) || peek(lx, 0) == '_') {
            adv(lx);
        }
        if (peek(lx, 0) == '.' && is_digit(peek(lx, 1))) {
            is_float = 1;
            adv(lx);
            while (is_digit(peek(lx, 0)) || peek(lx, 0) == '_') {
                adv(lx);
            }
        }
        if (peek(lx, 0) == 'e' || peek(lx, 0) == 'E') {
            size_t save_pos = lx->pos;
            uint32_t save_col = lx->col;
            adv(lx);
            if (peek(lx, 0) == '+' || peek(lx, 0) == '-') {
                adv(lx);
            }
            if (!is_digit(peek(lx, 0))) {
                lx->pos = save_pos;
                lx->col = save_col;
            } else {
                is_float = 1;
                while (is_digit(peek(lx, 0)) || peek(lx, 0) == '_') {
                    adv(lx);
                }
            }
        }
    }

    if (try_suffix(lx) == 2) {
        is_float = 1;
    }

    return emit(lx, mk(lx, is_float ? TK_FLOAT : TK_INT, start, lx->pos - start,
                       line, col));
}
