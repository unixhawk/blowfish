#include "lexer_internal.h"

Token scan_raw_c(Lexer *lx) {
    size_t brace = lx->pos;
    uint32_t brace_line = lx->line;
    uint32_t brace_col = lx->col;
    adv(lx); /* consumă `{` */

    size_t content_start = lx->pos;
    uint32_t content_line = lx->line;
    uint32_t content_col = lx->col;
    int depth = 1;

    while (lx->pos < lx->len) {
        char c = peek(lx, 0);

        if (c == '"' || c == '\'') {
            char quote = c;
            adv(lx);
            while (lx->pos < lx->len) {
                char d = peek(lx, 0);
                if (d == '\\') {
                    adv(lx);
                    if (lx->pos < lx->len) {
                        adv(lx);
                    }
                    continue;
                }
                if (d == quote) {
                    adv(lx);
                    break;
                }
                if (d == '\n') {
                    break; /* C strings nu trec peste rânduri */
                }
                adv(lx);
            }
            continue;
        }

        if (c == '/' && peek(lx, 1) == '/') {
            while (lx->pos < lx->len && peek(lx, 0) != '\n') {
                adv(lx);
            }
            continue;
        }

        if (c == '/' && peek(lx, 1) == '*') {
            adv(lx);
            adv(lx);
            while (lx->pos < lx->len) {
                if (peek(lx, 0) == '*' && peek(lx, 1) == '/') {
                    adv(lx);
                    adv(lx);
                    break;
                }
                adv(lx);
            }
            continue;
        }

        if (c == '{') {
            depth++;
            adv(lx);
            continue;
        }

        if (c == '}') {
            depth--;
            if (depth == 0) {
                size_t end = lx->pos;
                adv(lx);
                return emit(lx, mk(lx, TK_RAW_C, content_start,
                                   end - content_start, content_line,
                                   content_col));
            }
            adv(lx);
            continue;
        }

        adv(lx);
    }

    return err(lx, "E0110", "unterminated native block", brace_line, brace_col,
               brace);
}
