#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "lower_internal.h"
#include "slice_elem.h"

static bool parse_int_core(const char *s, uint32_t n, int64_t *out) {
    char tmp[128];
    if (n >= sizeof(tmp)) {
        return false;
    }
    size_t k = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (s[i] != '_') {
            tmp[k++] = s[i];
        }
    }
    tmp[k] = '\0';

    int base = 10;
    char *p = tmp;
    if (k > 2 && tmp[0] == '0' && (tmp[1] == 'x' || tmp[1] == 'X')) {
        base = 16;
        p = tmp + 2;
    } else if (k > 2 && tmp[0] == '0' && (tmp[1] == 'b' || tmp[1] == 'B')) {
        base = 2;
        p = tmp + 2;
    } else if (k > 2 && tmp[0] == '0' && (tmp[1] == 'o' || tmp[1] == 'O')) {
        base = 8;
        p = tmp + 2;
    }

    char *end = NULL;
    errno = 0;
    long long v = strtoll(p, &end, base);
    if (end == p || *end != '\0' || errno == ERANGE) {
        return false;
    }
    *out = (int64_t)v;
    return true;
}

bool lower_int_literal(L *l, BlowfishSpan span, const char *s, uint32_t n,
                       int64_t *out) {
    static const char *S[] = {"usize", "u64", "u32", "u16", "u8",
                              "i64",   "i32", "i16", "i8"};
    for (size_t i = 0; i < sizeof(S) / sizeof(S[0]); i++) {
        size_t m = strlen(S[i]);
        if (n > m && memcmp(s + n - m, S[i], m) == 0) {
            if (parse_int_core(s, (uint32_t)(n - m), out)) {
                return true;
            }
            diag_l(l, "E0400", span, "integer literal out of range");
            *out = 0;
            return false;
        }
    }
    if (parse_int_core(s, n, out)) {
        return true;
    }
    diag_l(l, "E0400", span, "integer literal out of range");
    *out = 0;
    return false;
}

double lower_float_literal(const char *s, uint32_t n) {
    char tmp[128];
    if (n >= sizeof(tmp)) {
        return 0.0;
    }
    memcpy(tmp, s, n);
    tmp[n] = '\0';
    size_t len = strlen(tmp);
    if (len > 3 && (strcmp(tmp + len - 3, "f32") == 0 ||
                    strcmp(tmp + len - 3, "f64") == 0)) {
        tmp[len - 3] = '\0';
    }
    return strtod(tmp, NULL);
}

static int cast_kind(L *l, TypeId id) {
    if (id == BLOW_NONE || id >= l->ast->node_count) {
        return -1;
    }
    AstNode *n = &l->ast->nodes[id];
    if (n->kind != N_TYPE_BASE) {
        return -1;
    }
    StrId s = n->as.type.name;
    if (lower_name_is(l, s, "i8")) return CAST_I8;
    if (lower_name_is(l, s, "i16")) return CAST_I16;
    if (lower_name_is(l, s, "i32")) return CAST_I32;
    if (lower_name_is(l, s, "i64")) return CAST_I64;
    if (lower_name_is(l, s, "u8")) return CAST_U8;
    if (lower_name_is(l, s, "u16")) return CAST_U16;
    if (lower_name_is(l, s, "u32")) return CAST_U32;
    if (lower_name_is(l, s, "u64")) return CAST_U64;
    if (lower_name_is(l, s, "usize")) return CAST_USIZE;
    if (lower_name_is(l, s, "f32")) return CAST_F32;
    if (lower_name_is(l, s, "f64")) return CAST_F64;
    return -1;
}

static bool ptr_elem_kind(L *l, TypeId t, uint8_t *elem) {
    if (t == BLOW_NONE || t >= l->ast->node_count) return false;
    AstNode *n = &l->ast->nodes[t];
    if (n->kind != N_TYPE_PTR) return false;
    TypeId inner = n->as.type.inner;
    if (inner == BLOW_NONE || inner >= l->ast->node_count) return false;
    AstNode *in = &l->ast->nodes[inner];
    if (in->kind != N_TYPE_BASE) return false;
    uint32_t len = 0;
    const char *s = ast_str(l->ast, in->as.type.name, &len);
    static const struct { const char *n; uint8_t code; } map[] = {
        {"bool", SLICE_BOOL}, {"i8", SLICE_I8}, {"u8", SLICE_U8},
        {"i16", SLICE_I16}, {"u16", SLICE_U16}, {"i32", SLICE_I32},
        {"u32", SLICE_U32}, {"i64", SLICE_I64}, {"u64", SLICE_U64},
        {"usize", SLICE_USIZE}, {"f32", SLICE_F32}, {"f64", SLICE_F64},
    };
    for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
        size_t m = strlen(map[i].n);
        if (len == m && memcmp(s, map[i].n, m) == 0) {
            *elem = map[i].code;
            return true;
        }
    }
    return false;
}

void lower_emit_cast(L *l, AstNode *n) {
    uint8_t pe = 0;
    if (ptr_elem_kind(l, n->as.cast.type, &pe)) {
        compile_expr(l, n->as.cast.value);
        emit_op(l, OP_PTR_CAST);
        chunk_emit(l->chunk, pe);
        return;
    }
    int kind = cast_kind(l, n->as.cast.type);
    compile_expr(l, n->as.cast.value);
    if (kind < 0) {
        diag_l(l, "E0203", n->span, "unsupported cast target");
        return;
    }
    emit_op(l, OP_CAST);
    chunk_emit(l->chunk, (uint8_t)kind);
}
