#include <stdint.h>
#include <string.h>

#include "lower_internal.h"

static bool name_is(const char *s, uint32_t n, const char *lit) {
    size_t m = strlen(lit);
    return n == (uint32_t)m && memcmp(s, lit, m) == 0;
}

static bool type_range(L *l, TypeId id, int64_t *lo, int64_t *hi,
                       StrId *name) {
    if (id == BLOW_NONE || id >= l->ast->node_count) {
        return false;
    }
    AstNode *n = &l->ast->nodes[id];
    if (n->kind != N_TYPE_BASE) {
        return false;
    }
    StrId sid = n->as.type.name;
    uint32_t len = 0;
    const char *s = ast_str(l->ast, sid, &len);

    if (name_is(s, len, "i8")) {
        *lo = -128; *hi = 127;
    } else if (name_is(s, len, "i16")) {
        *lo = -32768; *hi = 32767;
    } else if (name_is(s, len, "i32")) {
        *lo = INT32_MIN; *hi = INT32_MAX;
    } else if (name_is(s, len, "i64")) {
        *lo = INT64_MIN; *hi = INT64_MAX;
    } else if (name_is(s, len, "u8")) {
        *lo = 0; *hi = 255;
    } else if (name_is(s, len, "u16")) {
        *lo = 0; *hi = 65535;
    } else if (name_is(s, len, "u32")) {
        *lo = 0; *hi = 4294967295LL;
    } else if (name_is(s, len, "u64") || name_is(s, len, "usize")) {
        *lo = 0; *hi = INT64_MAX;
    } else {
        return false;
    }
    *name = sid;
    return true;
}

void lower_emit_range_check(L *l, TypeId type) {
    int64_t lo = 0, hi = 0;
    StrId name = BLOW_NONE;
    if (!type_range(l, type, &lo, &hi, &name)) {
        return;
    }
    emit_op(l, OP_RANGE);
    emit_u32(l, add_const(l, value_int(lo)));
    emit_u32(l, add_const(l, value_int(hi)));
    emit_u32(l, lower_name_id(l, name));
}

void lower_emit_binding_check(L *l, Binding *b) {
    if (b->type == BLOW_NONE) {
        return;
    }
    emit_op(l, b->global ? OP_GET_GLOBAL : OP_GET_LOCAL);
    emit_u32(l, (uint32_t)b->index);
    lower_emit_range_check(l, b->type);
    emit_op(l, OP_POP);
}
