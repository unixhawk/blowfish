#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "native_emit.h"

static bool reserve(NBuf *b, size_t extra) {
    if (b->n + extra + 1 <= b->cap) {
        return true;
    }
    size_t cap = b->cap ? b->cap : 512;
    while (cap < b->n + extra + 1) {
        cap *= 2;
    }
    char *p = (char *)realloc(b->s, cap);
    if (!p) {
        return false;
    }
    b->s = p;
    b->cap = cap;
    return true;
}

static void add(NBuf *b, const char *s, size_t n) {
    if (!reserve(b, n)) {
        return;
    }
    memcpy(b->s + b->n, s, n);
    b->n += n;
    b->s[b->n] = '\0';
}

void nbuff_addf(NBuf *b, const char *fmt, ...) {
    va_list ap, ap2;
    va_start(ap, fmt);
    va_copy(ap2, ap);
    char tmp[256];
    int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (n < 0) {
        va_end(ap2);
        return;
    }
    if ((size_t)n < sizeof(tmp)) {
        add(b, tmp, (size_t)n);
    } else {
        char *p = (char *)malloc((size_t)n + 1);
        if (p) {
            vsnprintf(p, (size_t)n + 1, fmt, ap2);
            add(b, p, (size_t)n);
            free(p);
        }
    }
    va_end(ap2);
}

bool ntype_info(const Ast *ast, TypeId t, NumKind *kind, const char **ctype) {
    if (t == BLOW_NONE || t >= ast->node_count) {
        return false;
    }
    AstNode *n = &ast->nodes[t];
    if (n->kind == N_TYPE_SLICE || n->kind == N_TYPE_PTR) {
        *kind = NK_SLICE;
        *ctype = "BlowSlice";
        return true;
    }
    if (n->kind != N_TYPE_BASE) {
        return false;
    }
    uint32_t len = 0;
    const char *name = ast_str(ast, n->as.type.name, &len);
    static const struct {
        const char *name;
        const char *ctype;
        NumKind     kind;
    } map[] = {
        {"bool", "bool", NK_BOOL},   {"i8", "int8_t", NK_INT},
        {"i16", "int16_t", NK_INT},  {"i32", "int32_t", NK_INT},
        {"i64", "int64_t", NK_INT},  {"u8", "uint8_t", NK_INT},
        {"u16", "uint16_t", NK_INT}, {"u32", "uint32_t", NK_INT},
        {"u64", "uint64_t", NK_INT}, {"usize", "size_t", NK_INT},
        {"f32", "float", NK_FLOAT},  {"f64", "double", NK_FLOAT},
        {"string", "const char *", NK_STR},
    };
    for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
        size_t m = strlen(map[i].name);
        if (len == m && memcmp(name, map[i].name, m) == 0) {
            *kind = map[i].kind;
            *ctype = map[i].ctype;
            return true;
        }
    }
    return false;
}

/* Maps a slice/ptr element to the numeric kind understood by the VM. The
 * numbers match SliceElem in src/value/slice_elem.h. */
bool ntype_slice_elem(const Ast *ast, TypeId t, uint8_t *elem) {
    if (t == BLOW_NONE || t >= ast->node_count) return false;
    AstNode *n = &ast->nodes[t];
    if (n->kind != N_TYPE_SLICE && n->kind != N_TYPE_PTR) return false;
    TypeId inner = n->as.type.inner;
    if (inner == BLOW_NONE || inner >= ast->node_count) return false;
    AstNode *e = &ast->nodes[inner];
    if (e->kind != N_TYPE_BASE) return false;
    uint32_t len = 0;
    const char *name = ast_str(ast, e->as.type.name, &len);
    static const struct { const char *name; uint8_t code; } map[] = {
        {"u8", 0}, {"i8", 1}, {"u16", 2}, {"i16", 3}, {"u32", 4},
        {"i32", 5}, {"u64", 6}, {"i64", 7}, {"usize", 8},
        {"f32", 9}, {"f64", 10},
    };
    for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
        size_t m = strlen(map[i].name);
        if (len == m && memcmp(name, map[i].name, m) == 0) {
            *elem = map[i].code;
            return true;
        }
    }
    return false;
}

/* Copies a native symbol name into buf. Returns false when the name does not
 * fit (no truncation) or is not a plain C identifier, so generated wrappers and
 * table strings can never be broken by odd identifier characters. */
bool nname_of(const Ast *ast, StrId id, char *buf, size_t cap) {
    uint32_t len = 0;
    const char *s = ast_str(ast, id, &len);
    if (len == 0 || len >= cap) {
        return false;
    }
    char c = s[0];
    if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_')) {
        return false;
    }
    for (uint32_t i = 0; i < len; i++) {
        c = s[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '_')) {
            return false;
        }
    }
    memcpy(buf, s, len);
    buf[len] = '\0';
    return true;
}

void narg_expr(NBuf *b, NumKind k, const char *ctype, uint32_t i) {
    if (k == NK_BOOL) {
        nbuff_addf(b, "%s(a[%u].as.b != 0)", i ? ", " : "", i);
    } else if (k == NK_FLOAT) {
        nbuff_addf(b, "%s((%s)a[%u].as.f)", i ? ", " : "", ctype, i);
    } else if (k == NK_STR) {
        nbuff_addf(b, "%sa[%u].as.str.data", i ? ", " : "", i);
    } else if (k == NK_SLICE) {
        nbuff_addf(b, "%sa[%u].as.slice", i ? ", " : "", i);
    } else {
        nbuff_addf(b, "%s((%s)a[%u].as.i)", i ? ", " : "", ctype, i);
    }
}
