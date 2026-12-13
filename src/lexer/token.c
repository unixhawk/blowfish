#include "token.h"

const char *token_kind_name(TokenKind kind) {
    switch (kind) {
#define X(id, name) \
    case id:        \
        return name;
        BLOW_TOKEN_KINDS(X)
#undef X
    }
    return "?";
}

bool token_ends_statement(TokenKind kind) {
    switch (kind) {
    case TK_IDENT:
    case TK_INT:
    case TK_FLOAT:
    case TK_STRING:
    case TK_RAW_C:
    case TK_KW_TRUE:
    case TK_KW_FALSE:
    case TK_KW_NIL:
    case TK_KW_SELF:
    case TK_KW_BOOL:
    case TK_KW_STRING:
    case TK_KW_LIST:
    case TK_KW_MAP:
    case TK_KW_ANY:
    case TK_KW_TASK:
    case TK_KW_THREAD:
    case TK_KW_CHANNEL:
    case TK_KW_ATOM:
    case TK_KW_I8:
    case TK_KW_I16:
    case TK_KW_I32:
    case TK_KW_I64:
    case TK_KW_U8:
    case TK_KW_U16:
    case TK_KW_U32:
    case TK_KW_U64:
    case TK_KW_USIZE:
    case TK_KW_F32:
    case TK_KW_F64:
    case TK_KW_RETURN:
    case TK_KW_BREAK:
    case TK_KW_CONTINUE:
    case TK_RPAREN:
    case TK_RBRACKET:
    case TK_RBRACE:
        return true;
    default:
        return false;
    }
}
