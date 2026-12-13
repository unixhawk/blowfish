#ifndef BLOW_AST_PAYLOAD_EXPR_H
#define BLOW_AST_PAYLOAD_EXPR_H

/* Payloads for statements, expressions and types. */

typedef struct {
    IdRange stmts;
} AstBlock;

typedef struct {
    NodeId expr;
} AstExprStmt;

typedef struct {
    NodeId   target;
    uint16_t op;
    NodeId   value;
} AstAssign;

typedef struct {
    NodeId value;
    bool   has_value;
} AstReturn;

typedef struct {
    NodeId value;
} AstThrow;

typedef struct {
    NodeId cond;
    NodeId then_block;
    NodeId else_stmt;
    bool   has_else;
} AstIf;

typedef struct {
    NodeId cond;
    NodeId body;
} AstWhile;

typedef struct {
    uint16_t op;
    NodeId   operand;
} AstUnary;

typedef struct {
    uint16_t op;
    NodeId   lhs;
    NodeId   rhs;
} AstBinary;

typedef struct {
    NodeId value;
    TypeId type;
} AstCast;

typedef struct {
    NodeId  callee;
    IdRange args; /* N_ARG */
} AstCall;

typedef struct {
    NodeId object;
    StrId  name;
} AstMember;

typedef struct {
    NodeId object;
    NodeId index;
} AstIndex;

typedef struct {
    IdRange items;
} AstList;

typedef struct {
    IdRange entries; /* N_MAP_ENTRY */
} AstMap;

typedef struct {
    NodeId lo;
    NodeId hi;
    bool   inclusive;
} AstRange;

typedef struct {
    NodeId  scrutinee;
    IdRange arms; /* N_MATCH_ARM */
} AstMatch;

typedef struct {
    NodeId pattern;
    NodeId body;
} AstMatchArm;

typedef struct {
    NodeId literal;
} AstPatLiteral;

typedef struct {
    StrId name;
    StrId enum_name; /* resolved by the verifier; BLOW_NONE if unknown */
} AstPatIdent;

typedef struct {
    StrId   name;
    StrId   enum_name; /* resolved by the verifier; BLOW_NONE if unknown */
    IdRange args;      /* NodeId patterns */
} AstPatVariant;

typedef struct {
    StrId  name;
    StrId  name2;
    bool   has_second;
    NodeId iterable;
    NodeId body;
} AstFor;

typedef struct {
    NodeId body;
    NodeId cond;
} AstRepeat;

typedef struct {
    NodeId cond;
} AstWait;

typedef struct {
    NodeId body;
    StrId  catch_name;
    NodeId catch_body;
} AstTry;

typedef struct {
    NodeId body;
} AstRaw;

typedef struct {
    NodeKind kind; /* N_TYPE_* */
    StrId    name; /* for bases */
    TypeId   inner;
    bool     is_volatile;
} AstType;

typedef struct {
    StrId text;
    bool  boolean;
} AstLiteral;

typedef struct {
    StrId name;
} AstIdent;

#endif /* BLOW_AST_PAYLOAD_EXPR_H */
