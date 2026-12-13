#include <stdio.h>
#include <string.h>

#include "token.h"
#include "verify_internal.h"

Ty ty_unknown(void) {
    Ty t;
    t.kind = TY_UNKNOWN;
    t.sym = NULL;
    return t;
}

bool str_is_c(const Ast *ast, StrId id, const char *s) {
    uint32_t n = 0;
    const char *t = ast_str(ast, id, &n);
    size_t m = strlen(s);
    return n == (uint32_t)m && memcmp(t, s, m) == 0;
}

bool is_int_name(const Ast *ast, StrId id) {
    static const char *N[] = {"i8", "i16", "i32", "i64",
                              "u8", "u16", "u32", "u64", "usize"};
    for (size_t i = 0; i < sizeof(N) / sizeof(N[0]); i++) {
        if (str_is_c(ast, id, N[i])) {
            return true;
        }
    }
    return false;
}

const char *ty_kind_name(TyKind k) {
    switch (k) {
    case TY_UNKNOWN: return "unknown";
    case TY_NIL: return "nil";
    case TY_BOOL: return "bool";
    case TY_INT: return "int";
    case TY_FLOAT: return "float";
    case TY_STRING: return "string";
    case TY_LIST: return "list";
    case TY_MAP: return "map";
    case TY_RANGE: return "range";
    case TY_CLASS: return "class";
    case TY_ENUM: return "enum";
    case TY_INTERFACE: return "interface";
    }
    return "?";
}

Ty ty_from_type(V *v, TypeId id) {
    Ty t = ty_unknown();
    if (id == BLOW_NONE || id >= v->ast->node_count) {
        return t;
    }
    AstNode *n = &v->ast->nodes[id];
    if (n->kind != N_TYPE_BASE) {
        return t;
    }
    StrId name = n->as.type.name;
    if (str_is_c(v->ast, name, "bool")) {
        t.kind = TY_BOOL;
    } else if (str_is_c(v->ast, name, "string")) {
        t.kind = TY_STRING;
    } else if (str_is_c(v->ast, name, "list")) {
        t.kind = TY_LIST;
    } else if (str_is_c(v->ast, name, "map")) {
        t.kind = TY_MAP;
    } else if (str_is_c(v->ast, name, "f32") || str_is_c(v->ast, name, "f64")) {
        t.kind = TY_FLOAT;
    } else if (is_int_name(v->ast, name)) {
        t.kind = TY_INT;
    } else {
        Sym *s = scope_find(v->scope, name);
        if (s) {
            if (s->kind == SYM_CLASS) {
                t.kind = TY_CLASS;
            } else if (s->kind == SYM_ENUM) {
                t.kind = TY_ENUM;
            } else if (s->kind == SYM_INTERFACE) {
                t.kind = TY_INTERFACE;
            }
            t.sym = s;
        }
    }
    return t;
}

void ty_display(V *v, Ty t, char *buf, size_t cap) {
    if ((t.kind == TY_CLASS || t.kind == TY_ENUM || t.kind == TY_INTERFACE) &&
        t.sym) {
        name_at(v->ast, t.sym->name, buf, cap);
        return;
    }
    snprintf(buf, cap, "%s", ty_kind_name(t.kind));
}

bool ty_assignable(V *v, Ty to, Ty from) {
    if (to.kind == TY_UNKNOWN || from.kind == TY_UNKNOWN) {
        return true;
    }
    if (from.kind == TY_NIL) {
        return true;
    }
    if (to.kind == TY_INTERFACE) {
        if (from.kind == TY_INTERFACE) {
            return to.sym == from.sym;
        }
        if (from.kind == TY_CLASS) {
            return class_implements(v, from.sym, to.sym);
        }
        return false;
    }
    if (to.kind != from.kind) {
        return false;
    }
    if ((to.kind == TY_CLASS || to.kind == TY_ENUM ||
         to.kind == TY_INTERFACE) &&
        to.sym && from.sym) {
        return to.sym == from.sym;
    }
    return true;
}


