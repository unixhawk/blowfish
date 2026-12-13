#include <string.h>

#include "lexer_internal.h"

typedef struct {
    const char *text;
    TokenKind   kind;
} Keyword;

static const Keyword KEYWORDS[] = {
    {"use", TK_KW_USE},           {"as", TK_KW_AS},
    {"const", TK_KW_CONST},       {"val", TK_KW_VAL},
    {"var", TK_KW_VAR},           {"func", TK_KW_FUNC},
    {"fn", TK_KW_FN},             {"class", TK_KW_CLASS},
    {"enum", TK_KW_ENUM},         {"interface", TK_KW_INTERFACE},
    {"from", TK_KW_FROM},         {"pub", TK_KW_PUB},
    {"extern", TK_KW_EXTERN},     {"native", TK_KW_NATIVE},
    {"raw", TK_KW_RAW},           {"if", TK_KW_IF},
    {"else", TK_KW_ELSE},         {"while", TK_KW_WHILE},
    {"for", TK_KW_FOR},           {"in", TK_KW_IN},
    {"repeat", TK_KW_REPEAT},     {"until", TK_KW_UNTIL},
    {"wait", TK_KW_WAIT},         {"match", TK_KW_MATCH},
    {"try", TK_KW_TRY},           {"catch", TK_KW_CATCH},
    {"return", TK_KW_RETURN},     {"break", TK_KW_BREAK},
    {"continue", TK_KW_CONTINUE}, {"throw", TK_KW_THROW},
    {"true", TK_KW_TRUE},         {"false", TK_KW_FALSE},
    {"nil", TK_KW_NIL},           {"spawn", TK_KW_SPAWN},
    {"thread", TK_KW_THREAD},     {"ref", TK_KW_REF},
    {"ptr", TK_KW_PTR},           {"slice", TK_KW_SLICE},
    {"volatile", TK_KW_VOLATILE}, {"atom", TK_KW_ATOM},
    {"self", TK_KW_SELF},         {"bool", TK_KW_BOOL},
    {"string", TK_KW_STRING},     {"list", TK_KW_LIST},
    {"map", TK_KW_MAP},           {"any", TK_KW_ANY},
    {"task", TK_KW_TASK},         {"channel", TK_KW_CHANNEL},
    {"i8", TK_KW_I8},             {"i16", TK_KW_I16},
    {"i32", TK_KW_I32},           {"i64", TK_KW_I64},
    {"u8", TK_KW_U8},             {"u16", TK_KW_U16},
    {"u32", TK_KW_U32},           {"u64", TK_KW_U64},
    {"usize", TK_KW_USIZE},       {"f32", TK_KW_F32},
    {"f64", TK_KW_F64},
};

TokenKind lookup_keyword(const char *s, size_t n) {
    size_t count = sizeof(KEYWORDS) / sizeof(KEYWORDS[0]);
    for (size_t i = 0; i < count; i++) {
        size_t m = strlen(KEYWORDS[i].text);
        if (m == n && memcmp(KEYWORDS[i].text, s, n) == 0) {
            return KEYWORDS[i].kind;
        }
    }
    return TK_IDENT;
}
