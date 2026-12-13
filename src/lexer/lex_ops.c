#include "lexer_internal.h"

Token lex_operator(Lexer *lx) {
    size_t start = lx->pos;
    uint32_t line = lx->line;
    uint32_t col = lx->col;
    char c = peek(lx, 0);

#define ONE(kind)                                                      \
    do {                                                               \
        adv(lx);                                                       \
        return emit(lx, mk(lx, kind, start, 1, line, col));            \
    } while (0)
#define TWO(kind)                                                      \
    do {                                                               \
        adv(lx);                                                       \
        adv(lx);                                                       \
        return emit(lx, mk(lx, kind, start, 2, line, col));            \
    } while (0)
#define THREE(kind)                                                    \
    do {                                                               \
        adv(lx);                                                       \
        adv(lx);                                                       \
        adv(lx);                                                       \
        return emit(lx, mk(lx, kind, start, 3, line, col));            \
    } while (0)

    switch (c) {
    case '(':
        lx->paren_depth++;
        ONE(TK_LPAREN);
    case ')':
        if (lx->paren_depth > 0) {
            lx->paren_depth--;
        }
        ONE(TK_RPAREN);
    case '[':
        lx->paren_depth++;
        ONE(TK_LBRACKET);
    case ']':
        if (lx->paren_depth > 0) {
            lx->paren_depth--;
        }
        ONE(TK_RBRACKET);
    case '{':
        lx->brace_depth++;
        ONE(TK_LBRACE);
    case '}':
        if (lx->brace_depth > 0) {
            lx->brace_depth--;
        }
        ONE(TK_RBRACE);
    case ',':
        ONE(TK_COMMA);
    case '@':
        ONE(TK_AT);
    case '~':
        ONE(TK_TILDE);
    case ';':
        return err(lx, "E0001", "semicolons are not part of the language",
                   line, col, start);
    case ':':
        if (peek(lx, 1) == ':') {
            TWO(TK_COLON_COLON);
        }
        ONE(TK_COLON);
    case '.':
        if (peek(lx, 1) == '.') {
            if (peek(lx, 2) == '=') {
                THREE(TK_DOT_DOT_EQ);
            }
            TWO(TK_DOT_DOT);
        }
        ONE(TK_DOT);
    case '?':
        if (peek(lx, 1) == '?' && peek(lx, 2) == '=') {
            THREE(TK_QUESTION_QUESTION_EQ);
        }
        return err(lx, "E0001", "unexpected `?`", line, col, start);
    case '+':
        if (peek(lx, 1) == '=') {
            TWO(TK_PLUS_EQ);
        }
        ONE(TK_PLUS);
    case '-':
        if (peek(lx, 1) == '=') {
            TWO(TK_MINUS_EQ);
        }
        ONE(TK_MINUS);
    case '*':
        if (peek(lx, 1) == '=') {
            TWO(TK_STAR_EQ);
        }
        ONE(TK_STAR);
    case '/':
        if (peek(lx, 1) == '=') {
            TWO(TK_SLASH_EQ);
        }
        ONE(TK_SLASH);
    case '%':
        if (peek(lx, 1) == '=') {
            TWO(TK_PERCENT_EQ);
        }
        ONE(TK_PERCENT);
    case '&':
        if (peek(lx, 1) == '&') {
            TWO(TK_AND_AND);
        }
        if (peek(lx, 1) == '=') {
            TWO(TK_AMP_EQ);
        }
        ONE(TK_AMP);
    case '|':
        if (peek(lx, 1) == '|') {
            TWO(TK_OR_OR);
        }
        if (peek(lx, 1) == '=') {
            TWO(TK_PIPE_EQ);
        }
        ONE(TK_PIPE);
    case '^':
        if (peek(lx, 1) == '=') {
            TWO(TK_CARET_EQ);
        }
        ONE(TK_CARET);
    case '!':
        if (peek(lx, 1) == '=') {
            TWO(TK_BANG_EQ);
        }
        ONE(TK_BANG);
    case '=':
        if (peek(lx, 1) == '=') {
            TWO(TK_EQ_EQ);
        }
        ONE(TK_ASSIGN);
    case '<':
        if (peek(lx, 1) == '<' && peek(lx, 2) == '=') {
            THREE(TK_SHL_EQ);
        }
        if (peek(lx, 1) == '<') {
            TWO(TK_SHL);
        }
        if (peek(lx, 1) == '=') {
            TWO(TK_LE);
        }
        ONE(TK_LT);
    case '>':
        if (peek(lx, 1) == '>' && peek(lx, 2) == '=') {
            THREE(TK_SHR_EQ);
        }
        if (peek(lx, 1) == '>') {
            TWO(TK_SHR);
        }
        if (peek(lx, 1) == '=') {
            TWO(TK_GE);
        }
        ONE(TK_GT);
    default:
        break;
    }

#undef ONE
#undef TWO
#undef THREE

    return err(lx, "E0001", "unexpected character", line, col, start);
}
