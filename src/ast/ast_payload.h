#ifndef BLOW_AST_PAYLOAD_H
#define BLOW_AST_PAYLOAD_H

/* Payload-uri pentru declarații și componente. Presupun NodeId/StrId/TypeId
 * și IdRange deja definite. */

typedef struct {
    IdRange decls;
} AstProgram;

typedef struct {
    IdRange path; /* StrId-uri */
    StrId   alias;
    bool    has_alias;
} AstUse;

typedef struct {
    StrId  name;
    TypeId type;
    bool   has_type;
    NodeId init;
} AstVar;

typedef struct {
    StrId   name;
    IdRange params; /* N_PARAM */
    TypeId  ret;
    bool    has_ret;
    NodeId  body;      /* N_BLOCK, dacă expr_body == false */
    NodeId  body_expr; /* expresie, dacă expr_body == true */
    bool    expr_body;
} AstFunc;

typedef struct {
    StrId  name;
    TypeId type;
} AstParam;

typedef struct {
    StrId  name;
    bool   has_name;
    NodeId value;
} AstArg;

typedef struct {
    NodeId key;
    NodeId value;
} AstMapEntry;

typedef struct {
    StrId    name;
    bool     repr_c;
    bool     device;
    bool     is_volatile;
    bool     has_endian;
    bool     endian_big;
    IdRange  interfaces; /* StrId */
    IdRange  fields;     /* N_FIELD */
    IdRange  methods;    /* N_FUNC */
} AstClass;

typedef struct {
    StrId  name;
    TypeId type;
} AstField;

typedef struct {
    StrId   name;
    IdRange methods; /* N_METHOD_SIG */
} AstInterface;

typedef struct {
    StrId   name;
    IdRange params; /* N_PARAM */
    TypeId  ret;
    bool    has_ret;
} AstMethodSig;

typedef struct {
    StrId   name;
    IdRange params;
    TypeId  ret;
    bool    has_ret;
} AstExtern;

typedef struct {
    StrId text;
} AstNative;

typedef struct {
    StrId   name;
    TypeId  base;
    bool    has_base;
    IdRange variants; /* N_VARIANT */
} AstEnum;

typedef struct {
    StrId   name;
    NodeId  value;
    bool    has_value;
    IdRange payload; /* TypeId */
    bool    has_payload;
} AstVariant;

#endif /* BLOW_AST_PAYLOAD_H */
