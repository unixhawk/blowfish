#include "lexer_internal.h"

Token scan_string(Lexer *lx) {
    size_t start = lx->pos;
    uint32_t line = lx->line;
    uint32_t col = lx->col;
    adv(lx); /* consumă ghilimeaua de deschidere */

    while (lx->pos < lx->len) {
        char c = peek(lx, 0);
        if (c == '"') {
            adv(lx);
            return emit(lx, mk(lx, TK_STRING, start, lx->pos - start, line,
                               col));
        }
        if (c == '\n') {
            break;
        }
        if (c != '\\') {
            adv(lx);
            continue;
        }

        adv(lx);
        char e = peek(lx, 0);
        switch (e) {
        case 'n':
        case 't':
        case 'r':
        case '\\':
        case '"':
        case '0':
            adv(lx);
            break;
        case 'x':
            adv(lx);
            for (int i = 0; i < 2; i++) {
                if (!is_hex(peek(lx, 0))) {
                    return err(lx, "E0001", "invalid \\x escape", line, col,
                               start);
                }
                adv(lx);
            }
            break;
        case 'u':
            adv(lx);
            if (peek(lx, 0) != '{') {
                return err(lx, "E0001", "expected `{` after \\u", line, col,
                           start);
            }
            adv(lx);
            if (!is_hex(peek(lx, 0))) {
                return err(lx, "E0001", "empty \\u escape", line, col, start);
            }
            while (is_hex(peek(lx, 0))) {
                adv(lx);
            }
            if (peek(lx, 0) != '}') {
                return err(lx, "E0001", "expected `}` after \\u", line, col,
                           start);
            }
            adv(lx);
            break;
        default:
            return err(lx, "E0001", "invalid escape sequence", line, col,
                       start);
        }
    }

    return err(lx, "E0110", "unterminated string", line, col, start);
}
