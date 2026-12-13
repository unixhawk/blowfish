#include <stdlib.h>
#include <string.h>

#include "lower_internal.h"

static bool literal_int(L *l, NodeId id, int64_t *out) {
    if (id == BLOW_NONE || id >= l->ast->node_count) {
        return false;
    }
    AstNode *n = &l->ast->nodes[id];
    if (n->kind != N_INT) {
        return false;
    }
    uint32_t len = 0;
    const char *s = ast_str(l->ast, n->as.literal.text, &len);
    return lower_int_literal(l, n->span, s, len, out);
}

int lower_enum_find(L *l, StrId name) {
    for (size_t i = 0; i < l->ecount; i++) {
        if (l->enums[i].name == name) {
            return (int)i;
        }
    }
    return -1;
}

int lower_variant_find(EnumEntry *e, StrId name) {
    for (uint32_t i = 0; i < e->variant_count; i++) {
        if (e->variants[i] == name) {
            return (int)i;
        }
    }
    return -1;
}

bool lower_variant_exists(L *l, StrId name) {
    for (size_t i = 0; i < l->ecount; i++) {
        if (lower_variant_find(&l->enums[i], name) >= 0) {
            return true;
        }
    }
    return false;
}

void lower_register_enum(L *l, NodeId id) {
    AstNode *n = &l->ast->nodes[id];
    EnumEntry e;
    memset(&e, 0, sizeof(e));
    e.name = n->as.enum_.name;
    e.has_base = n->as.enum_.has_base;
    e.name_id = lower_name_id(l, e.name);
    e.variant_count = n->as.enum_.variants.count;

    if (e.variant_count) {
        size_t bytes = e.variant_count;
        e.variants = (StrId *)calloc(bytes, sizeof(StrId));
        e.variant_ids = (uint32_t *)calloc(bytes, sizeof(uint32_t));
        e.variant_argc = (uint32_t *)calloc(bytes, sizeof(uint32_t));
        e.variant_numbers = (int64_t *)calloc(bytes, sizeof(int64_t));
    }

    int64_t next = 0;
    for (uint32_t i = 0; i < e.variant_count; i++) {
        NodeId vid = l->ast->extra[n->as.enum_.variants.start + i];
        AstNode *v = &l->ast->nodes[vid];
        e.variants[i] = v->as.variant.name;
        e.variant_ids[i] = lower_name_id(l, v->as.variant.name);
        e.variant_argc[i] =
            v->as.variant.has_payload ? v->as.variant.payload.count : 0;

        if (e.has_base) {
            int64_t num = next;
            if (v->as.variant.has_value) {
                if (!literal_int(l, v->as.variant.value, &num)) {
                    diag_l(l, "E0400", v->span,
                           "enum discriminant must be an integer literal");
                    num = next;
                }
            }
            e.variant_numbers[i] = num;
            next = num + 1;
        } else {
            e.variant_numbers[i] = (int64_t)i;
        }
    }

    if (l->ecount == l->ecap) {
        size_t cap = l->ecap ? l->ecap * 2 : 4;
        l->enums = (EnumEntry *)realloc(l->enums, cap * sizeof(EnumEntry));
        l->ecap = cap;
    }
    l->enums[l->ecount++] = e;
}

void lower_emit_enum_header(L *l, EnumEntry *e, int vi) {
    emit_op(l, OP_CONST);
    emit_u32(l, add_const(l, value_int(e->variant_numbers[vi])));
}

void lower_emit_enum_op(L *l, EnumEntry *e, int vi, uint32_t argc) {
    emit_op(l, OP_NEW_ENUM);
    emit_u32(l, e->name_id);
    emit_u32(l, e->variant_ids[vi]);
    emit_u32(l, argc);
}
