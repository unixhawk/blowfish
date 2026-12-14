#include <stdlib.h>
#include <string.h>

#include "verify_internal.h"

static const char *PRIMITIVE_TYPES[] = {
    "bool", "string", "list",   "map",   "any",    "task",  "thread",
    "channel", "Shared", "Error", "i8",   "i16",    "i32",   "i64",
    "u8",  "u16",  "u32",  "u64",  "usize",  "f32",  "f64",
};

static bool is_primitive_name(const Ast *ast, StrId id) {
    uint32_t n = 0;
    const char *s = ast_str(ast, id, &n);
    size_t count = sizeof(PRIMITIVE_TYPES) / sizeof(PRIMITIVE_TYPES[0]);
    for (size_t i = 0; i < count; i++) {
        size_t m = strlen(PRIMITIVE_TYPES[i]);
        if (n == m && memcmp(s, PRIMITIVE_TYPES[i], m) == 0) {
            return true;
        }
    }
    return false;
}

static bool is_fn_type_name(const Ast *ast, StrId id) {
    uint32_t n = 0;
    const char *s = ast_str(ast, id, &n);
    return n >= 3 && memcmp(s, "Fn_", 3) == 0;
}

static bool is_map_type_name(const Ast *ast, StrId id) {
    uint32_t n = 0;
    const char *s = ast_str(ast, id, &n);
    return n >= 4 && memcmp(s, "Map_", 4) == 0;
}

void check_type(V *v, TypeId id) {
    if (id == BLOW_NONE || id >= v->ast->node_count) {
        return;
    }
    AstNode *n = &v->ast->nodes[id];
    switch (n->kind) {
    case N_TYPE_PTR:
    case N_TYPE_REF:
    case N_TYPE_SLICE:
    case N_TYPE_ATOM:
        check_type(v, n->as.type.inner);
        break;
    case N_TYPE_BASE: {
        StrId name = n->as.type.name;
        if (is_primitive_name(v->ast, name)) {
            return;
        }
        Sym *sym = scope_find(v->scope, name);
        char nb[64];
        name_at(v->ast, name, nb, sizeof(nb));
        if (!sym) {
            /* `Fn_<ret>_<param>...` and `Map_<key>_<value>` are AOT-only
             * type spellings; the verifier keeps them opaque, like `any`. */
            if (is_fn_type_name(v->ast, name) ||
                is_map_type_name(v->ast, name)) {
                return;
            }
            diag(v, "E0217", n->span, "unknown type `%s`", nb);
        } else if (sym->kind != SYM_CLASS && sym->kind != SYM_ENUM &&
                   sym->kind != SYM_INTERFACE) {
            diag(v, "E0217", n->span, "`%s` is not a type", nb);
        }
        break;
    }
    default:
        break;
    }
}

void check_class_unique(V *v, AstNode *cls) {
    char cb[64];
    name_at(v->ast, cls->as.class_.name, cb, sizeof(cb));
    for (uint32_t i = 0; i < cls->as.class_.fields.count; i++) {
        NodeId fi = v->ast->extra[cls->as.class_.fields.start + i];
        StrId fn = v->ast->nodes[fi].as.field.name;
        for (uint32_t k = 0; k < i; k++) {
            NodeId fk = v->ast->extra[cls->as.class_.fields.start + k];
            if (v->ast->nodes[fk].as.field.name == fn) {
                char nb[64];
                name_at(v->ast, fn, nb, sizeof(nb));
                diag(v, "E0209", v->ast->nodes[fi].span,
                     "duplicate field `%s` in class `%s`", nb, cb);
                break;
            }
        }
    }
    for (uint32_t i = 0; i < cls->as.class_.methods.count; i++) {
        NodeId mi = v->ast->extra[cls->as.class_.methods.start + i];
        StrId mn = v->ast->nodes[mi].as.func.name;
        for (uint32_t k = 0; k < i; k++) {
            NodeId mk = v->ast->extra[cls->as.class_.methods.start + k];
            if (v->ast->nodes[mk].as.func.name == mn) {
                char nb[64];
                name_at(v->ast, mn, nb, sizeof(nb));
                diag(v, "E0209", v->ast->nodes[mi].span,
                     "duplicate method `%s` in class `%s`", nb, cb);
                break;
            }
        }
    }
}

static bool disc_value(V *v, AstNode *var, int64_t *out) {
    if (!var->as.variant.has_value) {
        return false;
    }
    NodeId id = var->as.variant.value;
    if (id == BLOW_NONE || id >= v->ast->node_count) {
        return false;
    }
    AstNode *lit = &v->ast->nodes[id];
    if (lit->kind != N_INT) {
        return false;
    }
    static const char *S[] = {"usize", "u64", "u32", "u16", "u8",
                              "i64",   "i32", "i16", "i8"};
    uint32_t len = 0;
    const char *s = ast_str(v->ast, lit->as.literal.text, &len);
    char buf[64];
    size_t k = 0;
    for (uint32_t i = 0; i < len && k + 1 < sizeof(buf); i++) {
        if (s[i] != '_') {
            buf[k++] = s[i];
        }
    }
    buf[k] = '\0';
    for (size_t i = 0; i < sizeof(S) / sizeof(S[0]); i++) {
        size_t m = strlen(S[i]);
        if (k > m && strcmp(buf + k - m, S[i]) == 0) {
            buf[k - m] = '\0';
            k -= m;
            break;
        }
    }
    int base = 10;
    char *p = buf;
    if (k > 2 && buf[0] == '0' && (buf[1] == 'x' || buf[1] == 'X')) {
        base = 16;
        p = buf + 2;
    } else if (k > 2 && buf[0] == '0' && (buf[1] == 'b' || buf[1] == 'B')) {
        base = 2;
        p = buf + 2;
    } else if (k > 2 && buf[0] == '0' && (buf[1] == 'o' || buf[1] == 'O')) {
        base = 8;
        p = buf + 2;
    }
    char *end = NULL;
    long long value = strtoll(p, &end, base);
    if (end == p || *end != '\0') {
        return false;
    }
    *out = (int64_t)value;
    return true;
}

void check_enum_unique(V *v, AstNode *en) {
    char eb[64];
    name_at(v->ast, en->as.enum_.name, eb, sizeof(eb));
    for (uint32_t i = 0; i < en->as.enum_.variants.count; i++) {
        NodeId vi = v->ast->extra[en->as.enum_.variants.start + i];
        AstNode *var = &v->ast->nodes[vi];
        for (uint32_t k = 0; k < i; k++) {
            NodeId vk = v->ast->extra[en->as.enum_.variants.start + k];
            if (v->ast->nodes[vk].as.variant.name == var->as.variant.name) {
                char nb[64];
                name_at(v->ast, var->as.variant.name, nb, sizeof(nb));
                diag(v, "E0209", var->span,
                     "duplicate variant `%s` in enum `%s`", nb, eb);
                break;
            }
        }
        int64_t ni = 0;
        if (!disc_value(v, var, &ni)) {
            continue;
        }
        for (uint32_t k = 0; k < i; k++) {
            NodeId vk = v->ast->extra[en->as.enum_.variants.start + k];
            int64_t nk = 0;
            if (disc_value(v, &v->ast->nodes[vk], &nk) && nk == ni) {
                diag(v, "E0209", var->span,
                     "duplicate discriminant value %lld in enum `%s`",
                     (long long)ni, eb);
                break;
            }
        }
    }
}
