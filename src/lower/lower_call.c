#include <string.h>

#include "lower_internal.h"

static int host_find(L *l, StrId name) {
    for (size_t i = 0; i < l->host_count; i++) {
        if (lower_name_is(l, name, l->host_names[i])) {
            return (int)i;
        }
    }
    return -1;
}

static void compile_args(L *l, AstNode *n) {
    for (uint32_t i = 0; i < n->as.call.args.count; i++) {
        NodeId aid = l->ast->extra[n->as.call.args.start + i];
        compile_expr(l, l->ast->nodes[aid].as.arg.value);
    }
}

static int field_index(ClassEntry *c, StrId name) {
    for (uint32_t i = 0; i < c->field_count; i++) {
        if (c->fields[i] == name) {
            return (int)i;
        }
    }
    return -1;
}

static void compile_new(L *l, AstNode *n, ClassEntry *c) {
    uint32_t argc = n->as.call.args.count;
    if (argc > c->field_count) {
        diag_l(l, "E0204", n->span,
               "constructor takes at most %u argument(s), got %u",
               c->field_count, argc);
        return;
    }
    for (uint32_t i = 0; i < argc; i++) {
        NodeId aid = l->ast->extra[n->as.call.args.start + i];
        AstNode *arg = &l->ast->nodes[aid];
        int fi = -1;
        if (arg->as.arg.has_name) {
            fi = field_index(c, arg->as.arg.name);
            if (fi < 0) {
                char nb[64];
                lower_name_buf(l, arg->as.arg.name, nb, sizeof(nb));
                diag_l(l, "E0208", arg->span, "class has no field `%s`", nb);
                return;
            }
        } else {
            fi = (int)i;
        }
        emit_op(l, OP_CONST);
        emit_u32(l, add_const(l, value_int((int64_t)c->field_nids[fi])));
        compile_expr(l, arg->as.arg.value);
    }
    emit_op(l, OP_NEW);
    emit_u32(l, c->class_nid);
    emit_u32(l, argc);
}

void compile_call(L *l, AstNode *n) {
    AstNode *callee = &l->ast->nodes[n->as.call.callee];
    uint32_t argc = n->as.call.args.count;

    if (callee->kind == N_MEMBER) {
        AstNode *obj = &l->ast->nodes[callee->as.member.object];
        if (obj->kind == N_IDENT && !l_lookup(l, obj->as.ident.name)) {
            int ci = lower_class_find(l, obj->as.ident.name);
            if (ci >= 0) {
                emit_op(l, OP_NIL);
                compile_args(l, n);
                emit_op(l, OP_INVOKE_STATIC);
                emit_u32(l, l->classes[ci].class_nid);
                emit_u32(l, lower_name_id(l, callee->as.member.name));
                emit_u32(l, argc);
                return;
            }
            int ei = lower_enum_find(l, obj->as.ident.name);
            if (ei >= 0) {
                EnumEntry *e = &l->enums[ei];
                int vi = lower_variant_find(e, callee->as.member.name);
                if (vi < 0) {
                    diag_l(l, "E0200", callee->span,
                           "enum has no such variant");
                    return;
                }
                if (argc != e->variant_argc[vi]) {
                    diag_l(l, "E0204", n->span,
                           "variant expects %u argument(s), got %u",
                           e->variant_argc[vi], argc);
                    return;
                }
                lower_emit_enum_header(l, e, vi);
                compile_args(l, n);
                lower_emit_enum_op(l, e, vi, argc);
                return;
            }
        }
        if (l->raw_depth == 0 &&
            (lower_name_is(l, callee->as.member.name, "read") ||
             lower_name_is(l, callee->as.member.name, "write") ||
             lower_name_is(l, callee->as.member.name, "ptr"))) {
            diag_l(l, "E0210", n->span,
                   "pointer access requires `raw` context");
            return;
        }
        if (lower_lock_call(l, n, callee)) {
            return;
        }
        if (lower_inline_method_call(l, n, callee)) {
            return;
        }
        compile_expr(l, callee->as.member.object);
        compile_args(l, n);
        emit_op(l, OP_INVOKE);
        emit_u32(l, lower_name_id(l, callee->as.member.name));
        emit_u32(l, argc);
        return;
    }

    if (callee->kind != N_IDENT) {
        lower_value_call(l, n, n->as.call.callee, argc);
        return;
    }

    if (l_lookup(l, callee->as.ident.name)) {
        lower_value_call(l, n, n->as.call.callee, argc);
        return;
    }

    int ci = lower_class_find(l, callee->as.ident.name);
    if (ci >= 0) {
        compile_new(l, n, &l->classes[ci]);
        return;
    }

    if (lower_name_is(l, callee->as.ident.name, "len")) {
        compile_args(l, n);
        emit_op(l, OP_LEN);
        return;
    }
    if (lower_name_is(l, callee->as.ident.name, "print")) {
        compile_args(l, n);
        emit_op(l, OP_PRINT);
        emit_u32(l, argc);
        return;
    }
    if (lower_name_is(l, callee->as.ident.name, "select")) {
        if (argc != 1) {
            diag_l(l, "E0204", n->span, "`select` expects a list of channels");
            return;
        }
        compile_args(l, n);
        emit_op(l, OP_SELECT);
        return;
    }
    if (lower_name_is(l, callee->as.ident.name, "yield")) {
        if (argc != 0) {
            diag_l(l, "E0204", n->span, "`yield` expects no arguments");
            return;
        }
        emit_op(l, OP_YIELD);
        return;
    }
    if (lower_object_ctor(l, n, callee->as.ident.name, argc)) {
        return;
    }
    if (lower_name_is(l, callee->as.ident.name, "grant")) {
        if (argc != 1) {
            diag_l(l, "E0204", n->span, "`grant` expects one argument");
            return;
        }
        compile_args(l, n);
        emit_op(l, OP_GRANT);
        return;
    }
    if (lower_name_is(l, callee->as.ident.name, "str")) {
        if (argc != 1) {
            diag_l(l, "E0204", n->span, "`str` expects one argument");
            return;
        }
        compile_args(l, n);
        emit_op(l, OP_STR);
        return;
    }
    if (host_find(l, callee->as.ident.name) >= 0) {
        compile_args(l, n);
        emit_op(l, OP_CALL_HOST);
        emit_u32(l, lower_name_id(l, callee->as.ident.name));
        emit_u32(l, argc);
        return;
    }
    if (lower_extern_call(l, n, callee->as.ident.name, argc)) return;
    int fi = func_find(l, callee->as.ident.name);
    if (fi < 0) {
        char nb[64];
        lower_name_buf(l, callee->as.ident.name, nb, sizeof(nb));
        diag_l(l, "E0202", callee->span, "undefined function `%s`", nb);
        return;
    }
    if (lower_inline_call(l, fi, n)) {
        return;
    }
    compile_args(l, n);
    emit_op(l, OP_CALL);
    emit_u32(l, l->funcs[fi].chunk);
    emit_u32(l, argc);
}
