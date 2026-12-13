#ifndef BLOW_AST_KIND_H
#define BLOW_AST_KIND_H

typedef enum {
    N_ERROR = 0,
    N_PROGRAM,

    /* declarations */
    N_USE,
    N_VAL,
    N_VAR,
    N_CONST,
    N_FUNC,
    N_CLASS,
    N_FIELD,
    N_INTERFACE,
    N_METHOD_SIG,
    N_ENUM,
    N_VARIANT,
    N_EXTERN,
    N_NATIVE,

    /* components */
    N_PARAM,
    N_ARG,
    N_MAP_ENTRY,

    /* statements */
    N_BLOCK,
    N_EXPR_STMT,
    N_ASSIGN,
    N_RETURN,
    N_THROW,
    N_IF,
    N_WHILE,
    N_BREAK,
    N_CONTINUE,

    /* expressions */
    N_INT,
    N_FLOAT,
    N_STRING,
    N_BOOL,
    N_NIL,
    N_IDENT,
    N_UNARY,
    N_BINARY,
    N_CAST,
    N_CALL,
    N_MEMBER,
    N_INDEX,
    N_LIST,
    N_MAP,
    N_RANGE,
    N_MATCH,
    N_MATCH_ARM,
    N_PAT_WILD,
    N_PAT_LITERAL,
    N_PAT_IDENT,
    N_PAT_VARIANT,
    N_FOR,
    N_REPEAT,
    N_WAIT,
    N_TRY,
    N_RAW,

    /* types */
    N_TYPE_BASE,
    N_TYPE_PTR,
    N_TYPE_REF,
    N_TYPE_SLICE,
    N_TYPE_ATOM
} NodeKind;

const char *ast_kind_name(NodeKind kind);

#endif /* BLOW_AST_KIND_H */
