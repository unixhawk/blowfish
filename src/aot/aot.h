#ifndef BLOW_AOT_H
#define BLOW_AOT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#include "ast.h"
#include "token.h"
#include "diag.h"

typedef enum {
    AOT_INT,
    AOT_BOOL,
    AOT_FLOAT,
    AOT_STRING,
    AOT_VOID,
    AOT_DYN,
    AOT_LIST_INT,
    AOT_LIST_FLOAT,
    AOT_LIST_BOOL,
    AOT_LIST_STRING,
    AOT_MAP_INT,
    AOT_MAP_FLOAT,
    AOT_MAP_BOOL,
    AOT_MAP_STRING,
    AOT_IMAP_INT,
    AOT_IMAP_FLOAT,
    AOT_IMAP_BOOL,
    AOT_IMAP_STRING,
    AOT_BMAP_INT,
    AOT_BMAP_FLOAT,
    AOT_BMAP_BOOL,
    AOT_BMAP_STRING,
    AOT_CHAN,
    AOT_SHARED,
    AOT_ATOM_INT,
    AOT_ATOM_FLOAT,
    AOT_ATOM_BOOL,
    AOT_SELECT,
    AOT_NIL,
    AOT_BAD
} AotType;

#define AOT_CLASS_BASE 1000
#define AOT_ENUM_BASE 2000
#define AOT_IFACE_BASE 3000
#define AOT_FUNC_BASE 4000
#define AOT_THREAD_BASE 4400
#define AOT_TASK_BASE 4500
#define AOT_MAX_CLASS 32
#define AOT_MAX_FIELD 16
#define AOT_MAX_METHOD 16
#define AOT_MAX_PARAM 8
#define AOT_MAX_SIG 64
#define AOT_MAX_LAMBDA 32
#define AOT_MAX_CAP 8
#define AOT_CAP_USE 32
#define AOT_MAX_WRAP 64

/*
 * Function values are represented by an AOT-only signature table. AotType
 * value AOT_FUNC_BASE + i names the AotSig at index i; the generated C type
 * is always the tagged `AotFn` struct. Function types are spelled in source
 * with the AOT-only name `Fn_<ret>_<param>...` (for example `Fn_i64_i64`).
 *
 * Captures are snapshots: scalars and strings are copied by value, lists and
 * maps copy their handle (so mutations alias, like VM values), class and
 * interface values are copied into the arena by value (matching AOT's
 * value-class convention), and function values are copied into the arena too.
 */
typedef struct {
    AotType  ret;
    uint32_t nparams;
    AotType  pt[AOT_MAX_PARAM];
} AotSig;

typedef struct {
    NodeId   node;
    char     cname[16];
    AotType  type;               /* AOT_FUNC_BASE + sig */
    uint32_t sig;
    uint32_t ncap;
    StrId    cap_name[AOT_MAX_CAP];
    AotType  cap_type[AOT_MAX_CAP];
    /* 0 int/bool, 1 float, 2 string, 3 list/map handle or boxed
     * class/interface value copy, 4 boxed function value copy. */
    int      cap_kind[AOT_MAX_CAP];
    uint32_t cap_slot[AOT_MAX_CAP];
} AotLambda;

typedef struct {
    char     cname[16];
    uint32_t func;               /* index into a->funcs */
    AotType  type;
} AotWrap;

typedef struct {
    StrId   name;
    uint32_t nmethods;
    StrId   mname[AOT_MAX_METHOD];
    AotType mret[AOT_MAX_METHOD];
    uint32_t nparams[AOT_MAX_METHOD];
    AotType ptype[AOT_MAX_METHOD][AOT_MAX_PARAM];
} AotIface;

typedef struct {
    NodeId  node;
    StrId   name;
    char    cname[16];
    uint32_t nfields;
    StrId   fname[AOT_MAX_FIELD];
    char    fcname[AOT_MAX_FIELD][8];
    AotType ftype[AOT_MAX_FIELD];
    uint32_t nifaces;
    StrId   ifaces[8];
} AotClass;

typedef struct {
    int     cls;
    NodeId  node;
    char    cname[12];
    AotType ret;
} AotMethod;

typedef struct {
    StrId   name;
    uint32_t nvars;
    StrId   vname[16];
    int64_t tag[16];
    bool    payload;
    bool    has_payload[16];
    AotType ptype[16];
} AotEnum;

typedef struct {
    StrId    name;
    char     cname[64];
    AotType  type;
    bool     is_ptr;
    bool     is_strbuf;
    int      cap_kind;           /* -1 when the symbol is not a capture */
    uint32_t cap_slot;
} AotSym;

typedef struct {
    StrId   name;
    uint32_t nparams;
    TypeId ptype[AOT_MAX_PARAM];
    TypeId ret;
    bool   has_ret;
} AotExtern;

typedef struct {
    Ast       *ast;
    DiagList  *diags;
    FILE      *out;
    AotSym    *syms;
    size_t     nsyms;
    size_t     csyms;
    uint32_t   vcounter;
    NodeId     funcs[64];
    char       fname[64][16];
    AotType    fret[64];
    uint32_t   nfuncs;
    AotClass   classes[AOT_MAX_CLASS];
    uint32_t   nclasses;
    AotMethod methods[64];
    uint32_t  nmethods;
    AotEnum   enums[32];
    uint32_t  nenums;
    AotIface  ifaces[16];
    uint32_t  nifaces;
    AotExtern externs[32];
    uint32_t  nexterns;
    AotSig    sigs[AOT_MAX_SIG];
    uint32_t  nsigs;
    AotLambda lambdas[AOT_MAX_LAMBDA];
    uint32_t  nlambdas;
    AotWrap   wraps[AOT_MAX_WRAP];
    uint32_t  nwraps;
    AotType   current_ret;
    bool      volatile_locals;
    char      try_name[16][12];
    uint32_t  ntry;
    uint32_t  loop_try[16];
    uint32_t  nloops;
    StrId     strbuf_names[16];
    uint32_t  nstrbuf;
    int        errors;
} Aot;

bool aot_emit(Ast *ast, NodeId program, FILE *out, DiagList *diags);

AotType aot_type(Aot *a, TypeId t);
const char *aot_ctype(Aot *a, AotType t);
bool aot_is_list(AotType t);
AotType aot_list_elem(AotType t);
AotType aot_list_of(AotType elem);
AotSym *aot_find(Aot *a, StrId name);
AotSym *aot_declare(Aot *a, StrId name, AotType type);
size_t aot_mark(Aot *a);
void aot_restore(Aot *a, size_t mark);
int aot_find_func(Aot *a, StrId name);
void aot_error(Aot *a, BlowfishSpan span, const char *msg);

bool aot_expr(Aot *a, NodeId id, AotType *type);
bool aot_call(Aot *a, NodeId id, AotType *type);
AotType aot_infer(Aot *a, NodeId id, bool *ok);
bool aot_builtin_call(Aot *a, AstNode *n, AotType *type, bool *handled);
bool aot_builtin_name(Aot *a, StrId id);
bool aot_string_binary(Aot *a, AstNode *n, TokenKind op, AotType l, AotType r,
                       AotType *type, bool *handled);
bool aot_stmt(Aot *a, NodeId id);
bool aot_block(Aot *a, NodeId id);
bool aot_for(Aot *a, AstNode *n);
bool aot_repeat(Aot *a, AstNode *n);
bool aot_match(Aot *a, AstNode *n);
bool aot_list_literal(Aot *a, AstNode *n, AotType *type);
bool aot_index_expr(Aot *a, AstNode *n, AotType *type);
bool aot_list_push_call(Aot *a, AstNode *call, bool *handled);
bool aot_index_assign(Aot *a, AstNode *assign, bool *handled);
void aot_emit_string(Aot *a, StrId id);
bool aot_is_map(AotType t);
AotType aot_map_of_value(AotType v);
AotType aot_map_of(AotType key, AotType val);
AotType aot_map_value(AotType t);
AotType aot_map_key_elem(AotType t);
bool aot_map_literal_type(Aot *a, AstNode *n, AotType *map_type);
bool aot_map_literal(Aot *a, AstNode *n, AotType *type);
bool aot_map_index_expr(Aot *a, AstNode *n, AotType ot, AotType *type);
bool aot_map_index_assign(Aot *a, AstNode *assign, AotType mtype,
                          NodeId objid);
bool aot_map_call(Aot *a, AstNode *call, AotType *type, bool *handled);
AotType aot_map_method_type(Aot *a, AstNode *call, AotType ot, bool *ok);
bool aot_map_named_type(Aot *a, StrId name, AotType *out);
bool aot_map_obj_expr(Aot *a, NodeId id, AotType *type);
void aot_emit_map_support(Aot *a);
bool aot_is_class(AotType t);
bool aot_is_enum(AotType t);
bool aot_is_payload_enum(Aot *a, AotType t);
bool aot_collect_enums(Aot *a, NodeId program);
AotEnum *aot_find_enum(Aot *a, StrId name);
AotEnum *aot_enum(Aot *a, AotType t);
AotType aot_enum_type(Aot *a, AotEnum *e);
int aot_enum_variant(AotEnum *e, StrId name);
const char *aot_enum_payload_field(AotType pt);
bool aot_enum_member(Aot *a, AstNode *member, AotType *type);
bool aot_enum_pattern(Aot *a, AotType t, AstNode *pat, int64_t *tag);
bool aot_enum_construct(Aot *a, AstNode *call, AotType *type, bool *handled);
AotType aot_enum_call_type(Aot *a, AstNode *call);
AotClass *aot_find_class(Aot *a, StrId name);
AotClass *aot_class(Aot *a, AotType t);
int aot_find_field(AotClass *c, StrId name);
bool aot_collect_classes(Aot *a, NodeId program);
void aot_emit_structs(Aot *a);
bool aot_class_constructor(Aot *a, AstNode *call, AotType *type);
bool aot_class_field(Aot *a, AstNode *member, AotType *type);
bool aot_class_field_set(Aot *a, AstNode *assign, bool *handled);
bool aot_collect_methods(Aot *a);
void aot_emit_method_protos(Aot *a);
bool aot_emit_methods(Aot *a);
bool aot_class_method_call(Aot *a, AstNode *call, AotType *type,
                           bool *handled);
AotMethod *aot_find_method(Aot *a, AotClass *c, StrId name);

bool aot_collect_ifaces(Aot *a, NodeId program);
AotIface *aot_find_iface(Aot *a, StrId name);
AotIface *aot_iface(Aot *a, AotType t);
AotType aot_iface_type(Aot *a, AotIface *i);
bool aot_is_iface(AotType t);
bool aot_class_implements(Aot *a, AotClass *c, AotIface *i);
void aot_emit_iface_structs(Aot *a);
void aot_emit_iface_protos(Aot *a);
bool aot_emit_iface_defs(Aot *a);
bool aot_iface_method_call(Aot *a, AstNode *call, AotType *type,
                           bool *handled);
bool aot_expr_as(Aot *a, NodeId id, AotType want, AotType *got);
void aot_emit_try_support(Aot *a);
void aot_emit_arena(Aot *a);
bool aot_try_stmt(Aot *a, AstNode *n);
bool aot_throw_stmt(Aot *a, AstNode *n);
void aot_unwind_to(Aot *a, uint32_t depth);
void aot_loop_enter(Aot *a);
void aot_loop_leave(Aot *a);
bool aot_has_try(Aot *a, NodeId id);
bool aot_emit_class_local(Aot *a, AotSym *s, AotType t, NodeId init);

bool aot_collect_ffi(Aot *a, NodeId program);
void aot_emit_ffi_protos(Aot *a);
void aot_emit_native(Aot *a, NodeId program);
AotExtern *aot_find_extern(Aot *a, StrId name);
const char *aot_ffi_ctype(Aot *a, TypeId t);
AotType aot_extern_type(Aot *a, AstNode *call, bool *handled);
bool aot_extern_call(Aot *a, AstNode *call, AotType *type, bool *handled);

bool aot_is_atom(AotType t);
AotType aot_atom_of(AotType t);
AotType aot_atom_value(AotType t);
AotType aot_atom_type_of(Aot *a, AstNode *call);
bool aot_atom_call(Aot *a, AstNode *call, AotType *type, bool *handled);
AotType aot_atom_method_type(Aot *a, AstNode *call, AotType ot, bool *ok);
bool aot_atom_method_call(Aot *a, AstNode *call, AotType *type,
                          bool *handled);
void aot_emit_atom_support(Aot *a);

bool aot_is_thread(AotType t);
AotType aot_thread_of(AotType ret);
AotType aot_thread_ret(AotType t);
bool aot_thread_expr(Aot *a, AstNode *n, AotType *type);
void aot_emit_thread_support(Aot *a);
void aot_emit_thread_wrappers(Aot *a);
AotType aot_thread_method_type(Aot *a, AstNode *call, AotType ot, bool *ok);
bool aot_thread_method_call(Aot *a, AstNode *call, AotType *type,
                            bool *handled);
bool aot_is_chan(AotType t);
AotType aot_channel_type_of(Aot *a, AstNode *call);
bool aot_channel_call(Aot *a, AstNode *call, AotType *type, bool *handled);
AotType aot_channel_method_type(Aot *a, AstNode *call, AotType ot, bool *ok);
bool aot_channel_method_call(Aot *a, AstNode *call, AotType *type,
                             bool *handled);
void aot_emit_channel_support(Aot *a);
bool aot_select_name(Aot *a, StrId id);
AotType aot_select_index_type(Aot *a, NodeId index);
bool aot_select_call(Aot *a, AstNode *call, AotType *type, bool *handled);
void aot_emit_select_support(Aot *a);
bool aot_is_shared(AotType t);
AotType aot_shared_type_of(Aot *a, AstNode *call);
bool aot_shared_call(Aot *a, AstNode *call, AotType *type, bool *handled);
AotType aot_shared_method_type(Aot *a, AstNode *call, AotType ot, bool *ok);
bool aot_shared_method_call(Aot *a, AstNode *call, AotType *type,
                            bool *handled);
void aot_emit_shared_support(Aot *a);
bool aot_is_task(AotType t);
AotType aot_task_of(AotType ret);
AotType aot_task_ret(AotType t);
bool aot_task_expr(Aot *a, AstNode *n, AotType *type);
void aot_emit_task_support(Aot *a);
void aot_emit_task_wrappers(Aot *a);
AotType aot_task_method_type(Aot *a, AstNode *call, AotType ot, bool *ok);
bool aot_task_method_call(Aot *a, AstNode *call, AotType *type,
                          bool *handled);
void aot_plan_strbufs(Aot *a, NodeId root);
bool aot_is_strbuf_name(Aot *a, StrId name);
bool aot_strbuf_scan(Aot *a, StrId name, NodeId root);
bool aot_strbuf_assign(Aot *a, AstNode *n, AstNode *t, AotSym *s);
bool aot_strbuf_local(Aot *a, AotSym *s, NodeId init);
void aot_emit_strbuf_support(Aot *a);

/* Function values and closures (AOT-only subset). */
bool aot_is_func(AotType t);
AotSig *aot_sig(Aot *a, AotType t);
AotType aot_func_ret(Aot *a, AotType t);
int aot_sig_add(Aot *a, AotType ret, const AotType *pt, uint32_t np);
bool aot_sig_ok(AotType ret, const AotType *pt, uint32_t np);
bool aot_fn_named_type(Aot *a, StrId name, AotType *out);
bool aot_named_type(Aot *a, StrId name, AotType *out);
bool aot_collect_fn(Aot *a, NodeId program);
void aot_emit_prelude(Aot *a);
void aot_emit_fn_support(Aot *a);
void aot_emit_fn_protos(Aot *a);
void aot_emit_fn_wraps(Aot *a);
bool aot_func_value(Aot *a, StrId name, AotType *type);
bool aot_func_type_of(Aot *a, StrId name, AotType *type);
bool aot_func_call(Aot *a, AstNode *call, AotType ftype, AotType *type);
AotLambda *aot_find_lambda(Aot *a, NodeId node);
bool aot_collect_lambdas(Aot *a);
bool aot_lambda_expr(Aot *a, NodeId id, AotType *type);
bool aot_emit_lambdas(Aot *a);
bool aot_capture_names(Aot *a, AstNode *fn, StrId *out, uint32_t *count);
bool aot_lambda_bind_caps(Aot *a, AotLambda *l);

#endif /* BLOW_AOT_H */
