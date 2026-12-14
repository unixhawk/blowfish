#include <stdint.h>
#include <string.h>

#include "lower_internal.h"

bool lower_layout_type(L *l, StrId name, uint32_t *size, uint32_t *align) {
    uint32_t nid = lower_name_id(l, name);
    bool found = false;
    uint32_t sz = 0, al = 1;
    for (uint32_t i = 0; i < l->prog->field_count; i++) {
        FieldDesc *f = &l->prog->fields[i];
        if (f->class_name != nid) continue;
        found = true;
        if (!f->class_size) return false;
        sz = f->class_size;
        if (f->size > al) al = f->size;
    }
    if (found) {
        *size = sz;
        *align = al;
        return true;
    }
    uint32_t len = 0;
    const char *s = ast_str(l->ast, name, &len);
    static const struct { const char *n; uint32_t size; } map[] = {
        {"bool", 1}, {"i8", 1}, {"u8", 1}, {"i16", 2}, {"u16", 2},
        {"i32", 4}, {"u32", 4}, {"f32", 4}, {"i64", 8}, {"u64", 8},
        {"usize", 8}, {"f64", 8},
    };
    for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
        size_t m = strlen(map[i].n);
        if (len == m && memcmp(s, map[i].n, m) == 0) {
            *size = *align = map[i].size;
            return true;
        }
    }
    return false;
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
    AstNode *a0 = &l->ast->nodes[a0id];
    AstNode *a0v = &l->ast->nodes[a0->as.arg.value];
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
        NodeId a1id = l->ast->extra[call->as.call.args.start + 1];
        AstNode *a1 = &l->ast->nodes[a1id];
        AstNode *a1v = &l->ast->nodes[a1->as.arg.value];
        if (a1v->kind != N_IDENT ||
            !lower_layout_offset(l, a0v->as.ident.name, a1v->as.ident.name,
                                 &size)) {
            diag_l(l, "E0203", a1v->span, "unknown field for offset_of");
            result = 0;
        } else {
            result = (int64_t)size;
        }
    }
    emit_op(l, OP_CONST);
    emit_u32(l, add_const(l, value_int(result)));
    return true;
}
