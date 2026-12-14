#include "lower_internal.h"

int lower_field_index(ClassEntry *c, StrId name) {
    for (uint32_t i = 0; i < c->field_count; i++) {
        if (c->fields[i] == name) {
            return (int)i;
        }
    }
    return -1;
}

void compile_new(L *l, AstNode *n, ClassEntry *c) {
    uint32_t argc = n->as.call.args.count;
    if (c->device) {
        if (argc != 1) {
            diag_l(l, "E0204", n->span,
                   "device constructor takes one pointer or address");
            return;
        }
        if (l->raw_depth == 0) {
            diag_l(l, "E0210", n->span,
                   "device construction requires `raw` context");
            return;
        }
        NodeId aid = l->ast->extra[n->as.call.args.start];
        compile_expr(l, l->ast->nodes[aid].as.arg.value);
        emit_op(l, OP_DEVICE);
        emit_u32(l, c->class_nid);
        return;
    }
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
            fi = lower_field_index(c, arg->as.arg.name);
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

