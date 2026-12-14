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
        /* nil is only valid for nullable types: pointers and `any` are
         * represented as unknown, interfaces explicitly. */
        return to.kind == TY_INTERFACE || to.kind == TY_NIL;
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

void check_class_args(V *v, AstNode *call, Sym *sym) {
    if (sym->node == BLOW_NONE || sym->node >= v->ast->node_count) {
        return;
    }
    AstNode *cls = &v->ast->nodes[sym->node];
    if (cls->kind != N_CLASS) {
        return;
    }
    uint32_t given = call->as.call.args.count;
    if (cls->as.class_.device) {
        if (given != 1) {
            diag(v, "E0204", call->span,
                 "device constructor takes one pointer or address");
        }
        if (v->raw_depth == 0) {
            diag(v, "E0210", call->span,
                 "device construction requires `raw` context");
        }
        return;
    }
    if (given > cls->as.class_.fields.count) {
        diag(v, "E0204", call->span,
             "constructor takes at most %u argument(s), got %u",
             cls->as.class_.fields.count, given);
        return;
    }
    for (uint32_t i = 0; i < given; i++) {
        NodeId aid = v->ast->extra[call->as.call.args.start + i];
        AstNode *arg = &v->ast->nodes[aid];
        NodeId found = BLOW_NONE;
        if (arg->as.arg.has_name) {
            for (uint32_t k = 0; k < cls->as.class_.fields.count; k++) {
                NodeId fid = v->ast->extra[cls->as.class_.fields.start + k];
                if (v->ast->nodes[fid].as.field.name == arg->as.arg.name) {
                    found = fid;
                    break;
                }
            }
            if (found == BLOW_NONE) {
                char nb[64];
                name_at(v->ast, arg->as.arg.name, nb, sizeof(nb));
                diag(v, "E0208", arg->span, "class has no field `%s`", nb);
                continue;
            }
        } else if (i < cls->as.class_.fields.count) {
            found = v->ast->extra[cls->as.class_.fields.start + i];
        }
        if (found == BLOW_NONE) {
            continue;
        }
        AstNode *f = &v->ast->nodes[found];
        char nb[64];
        name_at(v->ast, f->as.field.name, nb, sizeof(nb));
        Ty want = ty_from_type(v, f->as.field.type);
        Ty got = infer_expr(v, arg->as.arg.value);
        if (!ty_assignable(v, want, got)) {
            char wb[64], gb[64];
            ty_display(v, want, wb, sizeof(wb));
            ty_display(v, got, gb, sizeof(gb));
            diag(v, "E0203", arg->span,
                 "field `%s`: expected `%s`, got `%s`", nb, wb, gb);
        }
    }
}


