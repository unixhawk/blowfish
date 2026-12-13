#include "ast_kind.h"

const char *ast_kind_name(NodeKind kind) {
    switch (kind) {
    case N_ERROR: return "ERROR";
    case N_PROGRAM: return "PROGRAM";
    case N_USE: return "USE";
    case N_VAL: return "VAL";
    case N_VAR: return "VAR";
    case N_CONST: return "CONST";
    case N_FUNC: return "FUNC";
    case N_CLASS: return "CLASS";
    case N_FIELD: return "FIELD";
    case N_INTERFACE: return "INTERFACE";
    case N_METHOD_SIG: return "SIG";
    case N_ENUM: return "ENUM";
    case N_VARIANT: return "VARIANT";
    case N_EXTERN: return "EXTERN";
    case N_NATIVE: return "NATIVE_C";
    case N_PARAM: return "PARAM";
    case N_ARG: return "ARG";
    case N_MAP_ENTRY: return "ENTRY";
    case N_BLOCK: return "BLOCK";
    case N_EXPR_STMT: return "EXPR_STMT";
    case N_ASSIGN: return "ASSIGN";
    case N_RETURN: return "RETURN";
    case N_THROW: return "THROW";
    case N_IF: return "IF";
    case N_WHILE: return "WHILE";
    case N_BREAK: return "BREAK";
    case N_CONTINUE: return "CONTINUE";
    case N_INT: return "INT";
    case N_FLOAT: return "FLOAT";
    case N_STRING: return "STRING";
    case N_BOOL: return "BOOL";
    case N_NIL: return "NIL";
    case N_IDENT: return "IDENT";
    case N_UNARY: return "UNARY";
    case N_BINARY: return "BINARY";
    case N_CAST: return "CAST";
    case N_CALL: return "CALL";
    case N_MEMBER: return "MEMBER";
    case N_INDEX: return "INDEX";
    case N_LIST: return "LIST";
    case N_MAP: return "MAP";
    case N_RANGE: return "RANGE";
    case N_MATCH: return "MATCH";
    case N_MATCH_ARM: return "ARM";
    case N_PAT_WILD: return "WILD";
    case N_PAT_LITERAL: return "PAT_LITERAL";
    case N_PAT_IDENT: return "PAT_IDENT";
    case N_PAT_VARIANT: return "PAT_VARIANT";
    case N_FOR: return "FOR";
    case N_REPEAT: return "REPEAT";
    case N_WAIT: return "WAIT";
    case N_TRY: return "TRY";
    case N_RAW: return "RAW";
    case N_TYPE_BASE: return "TYPE";
    case N_TYPE_PTR: return "PTR";
    case N_TYPE_REF: return "REF";
    case N_TYPE_SLICE: return "SLICE";
    case N_TYPE_ATOM: return "ATOM";
    }
    return "?";
}
