#ifndef BLOW_LOWER_INTERNAL_H
#define BLOW_LOWER_INTERNAL_H
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "ast.h"
#include "bytecode.h"
#include "diag.h"
#include "lower.h"
#include "token.h"
typedef struct {
    StrId    name;
    int      index;
    bool     global;
    TypeId   type;
    uint32_t depth;
} Binding;
typedef struct {
    uint32_t *slots, count, cap;
} Caps;
typedef struct Scope {
    struct Scope *parent;
    Binding      *binds;
    size_t        n;
    size_t        cap;
} Scope;
typedef struct {
    StrId    name;
    uint32_t chunk;
    int      arity;
    NodeId   node;
    bool     external;
} FuncEntry;

typedef struct {
    StrId     name;
    uint32_t  class_nid;
    NodeId    class_node;
    StrId    *fields;
    uint32_t *field_nids;
    uint32_t  field_count;
    NodeId   *method_nodes;
    uint32_t *method_chunks;
    uint32_t  method_count;
    bool      device;
} ClassEntry;

typedef struct {
    StrId     name;
    uint32_t  name_id;
    bool      has_base;
    uint32_t  variant_count;
    StrId    *variants;
    uint32_t *variant_ids;
    uint32_t *variant_argc;
    int64_t  *variant_numbers;
} EnumEntry;

typedef struct {
    uint32_t  continue_to;
    size_t    try_base;
    bool      has_continue;
    uint32_t *breaks;
    size_t    bcount;
    size_t    bcap;
    uint32_t *conts;
    size_t    ccount;
    size_t    ccap;
} LoopCtx;

typedef struct {
    Ast      *ast;
    DiagList *diags;
    Program  *prog;
    int       errors;
    int       max_errors;

    Chunk *chunk;
    Scope *scope;
    Scope *root;
    int    locals;
    bool   top_level;
    uint32_t depth;
    Caps    *caps;

    FuncEntry *funcs;
    size_t     fcount;
    size_t     fcap;

    ClassEntry *classes;
    size_t      ccount;
    size_t      ccap;

    EnumEntry *enums;
    size_t     ecount;
    size_t     ecap;

    uint32_t *inl_names;
    size_t    inl_count;
    size_t    inl_cap;
    NodeId    cur_class;
    uint32_t  inline_count;
    uint32_t  inline_seq;
    uint32_t  synthetic_id;

    uint32_t *ret_jumps;
    size_t    ret_count;
    size_t    ret_cap;
    size_t    inline_active;
    size_t    inline_try_base;
    size_t    try_depth;
    size_t    raw_depth;
    TypeId    cur_ret;

    LoopCtx *loops;
    size_t   loop_count;
    size_t   loop_cap;

    const char *const *host_names;
    const uint32_t    *host_arities;
    size_t             host_count;
} L;

void l_scope_push(L *l, Scope *s);
void l_scope_pop(L *l, Scope *s);
Binding *l_lookup_local(Scope *s, StrId name);
Binding *l_lookup(L *l, StrId name);
Binding *l_declare(L *l, StrId name);

void emit_op(L *l, OpCode op);
void emit_u32(L *l, uint32_t value);
void patch_u32(L *l, uint32_t offset, uint32_t value);
uint32_t add_const(L *l, Value v);

void diag_l(L *l, const char *code, BlowfishSpan span, const char *fmt, ...);

int  func_find(L *l, StrId name);
void func_register(L *l, StrId name, uint32_t chunk, int arity, NodeId node);
bool lower_inline_call(L *l, int fi, AstNode *n);
bool lower_inline_ast(L *l, AstNode *fn, AstNode *n, uint32_t key);
bool lower_inline_method_call(L *l, AstNode *n, AstNode *member);
void compile_return(L *l, AstNode *n);

int  lower_class_find(L *l, StrId name);
void lower_register_class(L *l, NodeId id);
void lower_compile_class_methods(L *l);
void compile_class_method(L *l, NodeId id, uint32_t chunk);

int  lower_enum_find(L *l, StrId name);
int  lower_variant_find(EnumEntry *e, StrId name);
bool lower_variant_exists(L *l, StrId name);
void lower_register_enum(L *l, NodeId id);
void lower_emit_enum_header(L *l, EnumEntry *e, int vi);
void lower_emit_enum_op(L *l, EnumEntry *e, int vi, uint32_t argc);
void compile_match(L *l, AstNode *n);

void compile_expr(L *l, NodeId id); void compile_block(L *l, NodeId id);
void compile_var(L *l, AstNode *n); void compile_assign(L *l, AstNode *n);
void compile_stmt(L *l, NodeId id); void compile_function(L *l, NodeId id);
void compile_for(L *l, AstNode *n);
void compile_if(L *l, AstNode *n);
void compile_while(L *l, AstNode *n);
void compile_repeat(L *l, AstNode *n); void compile_wait(L *l, AstNode *n); bool lower_select(L *l, AstNode *call, AstNode *callee, uint32_t argc);
bool lower_layout_type(L *l, StrId name, uint32_t *size, uint32_t *align); bool lower_layout_offset(L *l, StrId cls, StrId field, uint32_t *off);
bool field_layout(L *l, TypeId t, int depth, uint32_t *size, uint32_t *align, uint32_t *kind, StrId *nested); bool lower_layout_intrinsic(L *l, AstNode *call, AstNode *callee, uint32_t argc); void compile_new(L *l, AstNode *n, ClassEntry *c);
void compile_try(L *l, AstNode *n);
void compile_raw(L *l, AstNode *n);
bool compile_spawn(L *l, AstNode *n);
bool compile_thread(L *l, AstNode *n);
bool compile_worker_expr(L *l, AstNode *n, TokenKind op);
void try_pop_to(L *l, size_t depth);
void lower_emit_range_check(L *l, TypeId type);
void lower_emit_binding_check(L *l, Binding *b);
void lower_emit_param_checks(L *l, AstNode *fn);

void loop_push(L *l);
void loop_set_continue(L *l, uint32_t off);
void loop_continue(L *l, BlowfishSpan span);
void loop_break(L *l, BlowfishSpan span);
void loop_finish(L *l);
bool loop_inside(L *l);
bool lower_int_literal(L *l, BlowfishSpan span, const char *s, uint32_t n, int64_t *out);
double lower_float_literal(const char *s, uint32_t n);
void     lower_name_buf(L *l, StrId id, char *buf, size_t cap);
bool     lower_name_is(L *l, StrId id, const char *s);
bool     lower_object_ctor(L *l, AstNode *n, StrId name, uint32_t argc);
bool     lower_emit_order(L *l, AstNode *n);
bool     lower_emit_ident(L *l, Binding *b, AstNode *n);
bool     compile_lambda(L *l, AstNode *n);
void     lower_value_call(L *l, AstNode *n, NodeId callee, uint32_t argc);
bool     lower_function_value(L *l, StrId name);
bool     lower_lock_call(L *l, AstNode *n, AstNode *member);
void     lower_register_externs(L *l, NodeId program);
bool     lower_extern_call(L *l, AstNode *n, StrId name, uint32_t argc);
uint32_t lower_name_id(L *l, StrId id);
void     compile_call(L *l, AstNode *n);
int  lower_method_id(L *l, StrId name);

#endif /* BLOW_LOWER_INTERNAL_H */
