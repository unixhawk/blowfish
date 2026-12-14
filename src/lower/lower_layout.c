#include <stdint.h>
#include <string.h>

#include "lower_internal.h"
#include "slice_elem.h"

static bool class_ast_layout(L *l, StrId name, int depth, uint32_t *size,
                             uint32_t *align);

static bool prim_layout(const char *s, uint32_t len, uint32_t *size,
                        uint32_t *align, uint32_t *kind) {
    static const struct { const char *n; uint32_t size, kind; } map[] = {
        {"bool", 1, SLICE_BOOL}, {"i8", 1, SLICE_I8}, {"u8", 1, SLICE_U8},
        {"i16", 2, SLICE_I16}, {"u16", 2, SLICE_U16},
        {"i32", 4, SLICE_I32}, {"u32", 4, SLICE_U32}, {"f32", 4, SLICE_F32},
        {"i64", 8, SLICE_I64}, {"u64", 8, SLICE_U64},
        {"usize", 8, SLICE_USIZE}, {"f64", 8, SLICE_F64},
    };
    for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
        size_t m = strlen(map[i].n);
        if (len == m && memcmp(s, map[i].n, m) == 0) {
            *size = *align = map[i].size;
            *kind = map[i].kind;
            return true;
        }
    }
    return false;
}

bool field_layout(L *l, TypeId t, int depth, uint32_t *size,
                         uint32_t *align, uint32_t *kind, StrId *nested) {
    if (t == BLOW_NONE || t >= l->ast->node_count) return false;
    AstNode *n = &l->ast->nodes[t];
    if (n->kind != N_TYPE_BASE) return false;
    uint32_t len = 0;
    const char *s = ast_str(l->ast, n->as.type.name, &len);
    if (prim_layout(s, len, size, align, kind)) {
        *nested = BLOW_NONE;
        return true;
    }
    if (!class_ast_layout(l, n->as.type.name, depth + 1, size, align)) {
        return false;
    }
    *kind = 255;
    *nested = n->as.type.name;
    return true;
}

static bool class_ast_layout(L *l, StrId name, int depth, uint32_t *size,
                             uint32_t *align) {
    if (depth > 8) return false;
    for (size_t i = 0; i < l->ast->node_count; i++) {
        AstNode *c = &l->ast->nodes[i];
        if (c->kind != N_CLASS || c->as.class_.name != name) continue;
        uint32_t off = 0, max_align = 1;
        for (uint32_t k = 0; k < c->as.class_.fields.count; k++) {
            NodeId fid = l->ast->extra[c->as.class_.fields.start + k];
            AstNode *f = &l->ast->nodes[fid];
            uint32_t sz = 0, al = 0, kind = 0;
            StrId nested = BLOW_NONE;
            if (!field_layout(l, f->as.field.type, depth, &sz, &al, &kind,
                              &nested)) {
                return false;
            }
            off = (off + al - 1) / al * al;
            off += sz;
            if (al > max_align) max_align = al;
        }
        if (!c->as.class_.fields.count) return false;
        *align = max_align;
        *size = (off + max_align - 1) / max_align * max_align;
        return true;
    }
    return false;
}

bool lower_layout_type(L *l, StrId name, uint32_t *size, uint32_t *align) {
    uint32_t len = 0;
    const char *s = ast_str(l->ast, name, &len);
    uint32_t kind = 0;
    if (prim_layout(s, len, size, align, &kind)) return true;
    return class_ast_layout(l, name, 0, size, align);
}

bool lower_layout_offset(L *l, StrId cls, StrId field, uint32_t *off) {
    uint32_t cid = lower_name_id(l, cls);
    uint32_t fid = lower_name_id(l, field);
    for (uint32_t i = 0; i < l->prog->field_count; i++) {
        FieldDesc *f = &l->prog->fields[i];
        if (f->class_name == cid && f->field_name == fid) {
            if (!f->class_size) return false;
            *off = f->offset;
            return true;
        }
    }
    return false;
}

bool lower_layout_intrinsic(L *l, AstNode *call, AstNode *callee,
                            uint32_t argc) {
    int which = -1;
    if (lower_name_is(l, callee->as.ident.name, "size_of")) which = 0;
    else if (lower_name_is(l, callee->as.ident.name, "align_of")) which = 1;
    else if (lower_name_is(l, callee->as.ident.name, "offset_of")) which = 2;
    if (which < 0) return false;
    uint32_t want = which == 2 ? 2 : 1;
    if (argc != want) {
        diag_l(l, "E0204", call->span, "layout intrinsic expects %u argument(s)",
               want);
        emit_op(l, OP_CONST);
        emit_u32(l, add_const(l, value_int(0)));
        return true;
    }
    NodeId a0id = l->ast->extra[call->as.call.args.start];
    AstNode *a0v = &l->ast->nodes[l->ast->nodes[a0id].as.arg.value];
    if (a0v->kind != N_IDENT) {
        diag_l(l, "E0203", a0v->span, "layout intrinsic expects a type name");
        emit_op(l, OP_CONST);
        emit_u32(l, add_const(l, value_int(0)));
        return true;
    }
    uint32_t size = 0, align = 0;
    if (!lower_layout_type(l, a0v->as.ident.name, &size, &align)) {
        diag_l(l, "E0203", a0v->span, "type has no fixed layout");
        emit_op(l, OP_CONST);
        emit_u32(l, add_const(l, value_int(0)));
        return true;
    }
    int64_t result = which == 0 ? (int64_t)size
                     : which == 1 ? (int64_t)align : 0;
    if (which == 2) {
        uint32_t off = 0;
        NodeId a1id = l->ast->extra[call->as.call.args.start + 1];
        AstNode *a1v = &l->ast->nodes[l->ast->nodes[a1id].as.arg.value];
        if (a1v->kind != N_IDENT ||
            !lower_layout_offset(l, a0v->as.ident.name, a1v->as.ident.name,
                                 &off)) {
            diag_l(l, "E0203", a1v->span, "unknown field for offset_of");
        } else {
            result = (int64_t)off;
        }
    }
    emit_op(l, OP_CONST);
    emit_u32(l, add_const(l, value_int(result)));
    return true;
}
