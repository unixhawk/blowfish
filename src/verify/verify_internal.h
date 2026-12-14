#ifndef BLOW_VERIFY_INTERNAL_H
#define BLOW_VERIFY_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ast.h"
#include "blow.h"
#include "verify.h"

typedef enum {
    SYM_VAR,
    SYM_CONST,
    SYM_FUNC,
    SYM_CLASS,
    SYM_ENUM,
    SYM_INTERFACE,
    SYM_EXTERN
} SymKind;

typedef enum {
    TY_UNKNOWN,
    TY_NIL,
    TY_BOOL,
    TY_INT,
    TY_FLOAT,
    TY_STRING,
    TY_LIST,
    TY_MAP,
    TY_RANGE,
    TY_CLASS,
    TY_ENUM,
    TY_INTERFACE
} TyKind;

typedef struct {
    StrId       name;
    SymKind     kind;
    int         arity; /* only for functions */
    TypeId      type;  /* declared type, if any */
    NodeId      node;  /* the declaration, for enum/class/function */
    BlowfishSpan span;

    /* Inferred type for bindings without an annotation. */
    bool   has_inferred;
    TyKind inferred_kind;
    StrId  inferred_name;
    bool   is_mutable;
} Sym;

typedef struct Scope {
    struct Scope *parent;
    Sym          *syms;
    size_t        n;
    size_t        cap;
} Scope;

typedef struct {
    TyKind kind;
    Sym   *sym;
} Ty;

typedef struct {
    NodeId node;
    TyKind kind;
    StrId  name;
} RetInfer;

typedef struct {
    Verifier *v;
    Ast      *ast;
    Scope    *scope;
    int       errors;
    TypeId    current_ret;
    StrId     current_class;
    int       loop_depth;
    int       raw_depth;
    bool      quiet; /* no diagnostics in pre-passes */

    RetInfer *rets;
    size_t    rcount;
    size_t    rcap;

    NodeId *mut_stack;
    size_t  mut_count;
    size_t  mut_cap;
} V;

void scope_init(Scope *s, Scope *parent);
void scope_free(Scope *s);
void scope_push(V *v, Scope *s);
void scope_pop(V *v, Scope *s);
Sym *scope_find_local(Scope *s, StrId name);
Sym *scope_find(Scope *s, StrId name);

void diag(V *v, const char *code, BlowfishSpan span, const char *fmt, ...);
void name_at(const Ast *ast, StrId id, char *buf, size_t cap);
Sym *declare(V *v, StrId name, SymKind kind, int arity, BlowfishSpan span);

Ty          ty_unknown(void);
bool        str_is_c(const Ast *ast, StrId id, const char *s);
bool        is_int_name(const Ast *ast, StrId id);
const char *ty_kind_name(TyKind k);
Ty          ty_from_type(V *v, TypeId id);
void        ty_display(V *v, Ty t, char *buf, size_t cap);
bool        ty_assignable(V *v, Ty to, Ty from);
Ty          infer_expr(V *v, NodeId id);
void        infer_store(V *v, Sym *s, NodeId expr);
void        infer_store_ty(Sym *s, Ty t);
void        infer_func_returns(V *v, NodeId program);
void        scan_returns(V *v, AstNode *fn, Ty *ret, bool *has,
                         bool *conflict);
bool        class_method_mutates(V *v, Sym *cls, StrId name);
void        ret_infer_set(V *v, NodeId node, Ty t);
bool        ret_infer_get(V *v, NodeId node, Ty *out);

NodeId verify_find_class_method(V *v, AstNode *cls, StrId name);
NodeId verify_find_iface_method(V *v, AstNode *iface, StrId name);

bool class_implements(V *v, Sym *cls, Sym *iface);
void check_class_interfaces(V *v, AstNode *cls);
bool class_has_field(V *v, Sym *cls, StrId name);
Ty   class_field_type(V *v, Sym *cls, StrId name);
bool owner_has_method(V *v, Sym *owner, StrId name);
Ty   owner_method_ret(V *v, Sym *owner, StrId name);
void check_member_field(V *v, AstNode *member);
void check_member_call(V *v, AstNode *call, AstNode *member);
void check_method_args(V *v, Sym *owner, AstNode *member, AstNode *call);

void check_type(V *v, TypeId id);
void check_expr(V *v, NodeId id);
void check_condition(V *v, NodeId cond, const char *what);
void check_match(V *v, AstNode *n);
void verify_check_args(V *v, IdRange args);
void verify_call_arg_types(V *v, AstNode *call, Sym *sym);
NodeId verify_find_variant(V *v, Sym *en, StrId name);
void check_stmt(V *v, NodeId id);
void check_assign(V *v, AstNode *n);
void check_block(V *v, NodeId id);
void check_func_body(V *v, AstNode *n);
void check_decl_body(V *v, NodeId id);
void check_var_decl(V *v, AstNode *n);
void check_class_args(V *v, AstNode *call, Sym *sym);
void check_class_unique(V *v, AstNode *cls);
void check_enum_unique(V *v, AstNode *en);
void check_func_exit(V *v, AstNode *fn);
void declare_top(V *v, NodeId id);
void declare_builtins(V *v);
void bind_pattern(V *v, NodeId pattern, Ty scrutinee);

#endif /* BLOW_VERIFY_INTERNAL_H */
