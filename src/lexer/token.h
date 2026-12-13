#ifndef BLOW_TOKEN_H
#define BLOW_TOKEN_H

#include <stdbool.h>
#include <stddef.h>

#include "blow.h"

/*
 * Lista completă a tokenilor. Se folosește ca X-macro: din ea se generează
 * enum-ul și tabelul de nume, ca să nu poată diverge.
 */
#define BLOW_TOKEN_KINDS(X)        \
    X(TK_EOF, "EOF")               \
    X(TK_ERROR, "ERROR")           \
    X(TK_NEWLINE, "NEWLINE")       \
    X(TK_IDENT, "IDENT")           \
    X(TK_INT, "INT")               \
    X(TK_FLOAT, "FLOAT")           \
    X(TK_STRING, "STRING")         \
    X(TK_RAW_C, "RAW_C")           \
    X(TK_KW_USE, "KW_USE")         \
    X(TK_KW_AS, "KW_AS")           \
    X(TK_KW_CONST, "KW_CONST")     \
    X(TK_KW_VAL, "KW_VAL")         \
    X(TK_KW_VAR, "KW_VAR")         \
    X(TK_KW_FUNC, "KW_FUNC")       \
    X(TK_KW_FN, "KW_FN")           \
    X(TK_KW_CLASS, "KW_CLASS")     \
    X(TK_KW_ENUM, "KW_ENUM")       \
    X(TK_KW_INTERFACE, "KW_INTERFACE") \
    X(TK_KW_FROM, "KW_FROM")       \
    X(TK_KW_PUB, "KW_PUB")         \
    X(TK_KW_EXTERN, "KW_EXTERN")   \
    X(TK_KW_NATIVE, "KW_NATIVE")   \
    X(TK_KW_RAW, "KW_RAW")         \
    X(TK_KW_IF, "KW_IF")           \
    X(TK_KW_ELSE, "KW_ELSE")       \
    X(TK_KW_WHILE, "KW_WHILE")     \
    X(TK_KW_FOR, "KW_FOR")         \
    X(TK_KW_IN, "KW_IN")           \
    X(TK_KW_REPEAT, "KW_REPEAT")   \
    X(TK_KW_UNTIL, "KW_UNTIL")     \
    X(TK_KW_WAIT, "KW_WAIT")       \
    X(TK_KW_MATCH, "KW_MATCH")     \
    X(TK_KW_TRY, "KW_TRY")         \
    X(TK_KW_CATCH, "KW_CATCH")     \
    X(TK_KW_RETURN, "KW_RETURN")   \
    X(TK_KW_BREAK, "KW_BREAK")     \
    X(TK_KW_CONTINUE, "KW_CONTINUE") \
    X(TK_KW_THROW, "KW_THROW")     \
    X(TK_KW_TRUE, "KW_TRUE")       \
    X(TK_KW_FALSE, "KW_FALSE")     \
    X(TK_KW_NIL, "KW_NIL")         \
    X(TK_KW_SPAWN, "KW_SPAWN")     \
    X(TK_KW_THREAD, "KW_THREAD")   \
    X(TK_KW_REF, "KW_REF")         \
    X(TK_KW_PTR, "KW_PTR")         \
    X(TK_KW_SLICE, "KW_SLICE")     \
    X(TK_KW_VOLATILE, "KW_VOLATILE") \
    X(TK_KW_ATOM, "KW_ATOM")       \
    X(TK_KW_SELF, "KW_SELF")       \
    X(TK_KW_BOOL, "KW_BOOL")       \
    X(TK_KW_STRING, "KW_STRING")   \
    X(TK_KW_LIST, "KW_LIST")       \
    X(TK_KW_MAP, "KW_MAP")         \
    X(TK_KW_ANY, "KW_ANY")         \
    X(TK_KW_TASK, "KW_TASK")       \
    X(TK_KW_CHANNEL, "KW_CHANNEL") \
    X(TK_KW_I8, "KW_I8")           \
    X(TK_KW_I16, "KW_I16")         \
    X(TK_KW_I32, "KW_I32")         \
    X(TK_KW_I64, "KW_I64")         \
    X(TK_KW_U8, "KW_U8")           \
    X(TK_KW_U16, "KW_U16")         \
    X(TK_KW_U32, "KW_U32")         \
    X(TK_KW_U64, "KW_U64")         \
    X(TK_KW_USIZE, "KW_USIZE")     \
    X(TK_KW_F32, "KW_F32")         \
    X(TK_KW_F64, "KW_F64")         \
    X(TK_PLUS, "PLUS")             \
    X(TK_MINUS, "MINUS")           \
    X(TK_STAR, "STAR")             \
    X(TK_SLASH, "SLASH")           \
    X(TK_PERCENT, "PERCENT")       \
    X(TK_PLUS_EQ, "PLUS_EQ")       \
    X(TK_MINUS_EQ, "MINUS_EQ")     \
    X(TK_STAR_EQ, "STAR_EQ")       \
    X(TK_SLASH_EQ, "SLASH_EQ")     \
    X(TK_PERCENT_EQ, "PERCENT_EQ") \
    X(TK_AMP, "AMP")               \
    X(TK_PIPE, "PIPE")             \
    X(TK_CARET, "CARET")           \
    X(TK_TILDE, "TILDE")           \
    X(TK_BANG, "BANG")             \
    X(TK_AMP_EQ, "AMP_EQ")         \
    X(TK_PIPE_EQ, "PIPE_EQ")       \
    X(TK_CARET_EQ, "CARET_EQ")     \
    X(TK_SHL, "SHL")               \
    X(TK_SHR, "SHR")               \
    X(TK_SHL_EQ, "SHL_EQ")         \
    X(TK_SHR_EQ, "SHR_EQ")         \
    X(TK_AND_AND, "AND_AND")       \
    X(TK_OR_OR, "OR_OR")           \
    X(TK_EQ_EQ, "EQ_EQ")           \
    X(TK_BANG_EQ, "BANG_EQ")       \
    X(TK_LT, "LT")                 \
    X(TK_LE, "LE")                 \
    X(TK_GT, "GT")                 \
    X(TK_GE, "GE")                 \
    X(TK_ASSIGN, "ASSIGN")         \
    X(TK_DOT, "DOT")               \
    X(TK_DOT_DOT, "DOT_DOT")       \
    X(TK_DOT_DOT_EQ, "DOT_DOT_EQ") \
    X(TK_COLON, "COLON")           \
    X(TK_COLON_COLON, "COLON_COLON") \
    X(TK_QUESTION_QUESTION_EQ, "QUESTION_QUESTION_EQ") \
    X(TK_COMMA, "COMMA")           \
    X(TK_AT, "AT")                 \
    X(TK_LPAREN, "LPAREN")         \
    X(TK_RPAREN, "RPAREN")         \
    X(TK_LBRACKET, "LBRACKET")     \
    X(TK_RBRACKET, "RBRACKET")     \
    X(TK_LBRACE, "LBRACE")         \
    X(TK_RBRACE, "RBRACE")

typedef enum {
#define X(id, name) id,
    BLOW_TOKEN_KINDS(X)
#undef X
} TokenKind;

typedef struct {
    TokenKind    kind;
    BlowfishSpan span;
    const char  *start; /* pointer în sursă, NU e NUL-terminat */
    size_t       len;
} Token;

const char *token_kind_name(TokenKind kind);

/* Adevărat dacă un newline după acest token termină un statement. */
bool token_ends_statement(TokenKind kind);

#endif /* BLOW_TOKEN_H */
