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
