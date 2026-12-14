#include "aot.h"

/* Emits call expressions. Function values are detected first so a local
 * shadows a top-level function or class of the same name. */
bool aot_call(Aot *a, NodeId id, AotType *type) {
    AstNode *n = &a->ast->nodes[id];
    if (n->as.call.callee >= a->ast->node_count) return false;
    AstNode *c = &a->ast->nodes[n->as.call.callee];
    if (c->kind == N_IDENT) {
        AotSym *ls = aot_find(a, c->as.ident.name);
        if (ls && aot_is_func(ls->type)) {
            return aot_func_call(a, n, ls->type, type);
        }
    } else if (c->kind == N_FUNC) {
        bool cok = true;
        AotType ct = aot_infer(a, n->as.call.callee, &cok);
        if (cok && aot_is_func(ct)) return aot_func_call(a, n, ct, type);
    }
    if (c->kind == N_IDENT && aot_find_class(a, c->as.ident.name)) {
        return aot_class_constructor(a, n, type);
    }
    bool handled = false;
    if (!aot_enum_construct(a, n, type, &handled)) return false;
    if (handled) return true;
    handled = false;
    if (!aot_iface_method_call(a, n, type, &handled)) return false;
    if (handled) return true;
    handled = false;
    if (!aot_class_method_call(a, n, type, &handled)) return false;
    if (handled) return true;
    handled = false;
    if (!aot_map_call(a, n, type, &handled)) return false;
    if (handled) return true;
    handled = false;
    if (!aot_shared_call(a, n, type, &handled)) return false;
    if (handled) return true;
    handled = false;
    if (!aot_shared_method_call(a, n, type, &handled)) return false;
    if (handled) return true;
    handled = false;
    if (!aot_channel_call(a, n, type, &handled)) return false;
    if (handled) return true;
    handled = false;
    if (!aot_channel_method_call(a, n, type, &handled)) return false;
    if (handled) return true;
    handled = false;
    if (!aot_atom_call(a, n, type, &handled)) return false;
    if (handled) return true;
    handled = false;
    if (!aot_atom_method_call(a, n, type, &handled)) return false;
    if (handled) return true;
    handled = false;
    if (!aot_task_method_call(a, n, type, &handled)) return false;
    if (handled) return true;
    handled = false;
    if (!aot_thread_method_call(a, n, type, &handled)) return false;
    if (handled) return true;
    handled = false;
    if (!aot_extern_call(a, n, type, &handled)) return false;
    if (handled) return true;
    handled = false;
    if (!aot_select_call(a, n, type, &handled)) return false;
    if (handled) return true;
    if (c->kind != N_IDENT) {
        aot_error(a, n->span, "only named functions are supported");
        return false;
    }
    bool builtin = false;
    if (!aot_builtin_call(a, n, type, &builtin)) return false;
    if (builtin) return true;
    int fi = aot_find_func(a, c->as.ident.name);
    if (fi < 0) {
        aot_error(a, n->span, "unknown or unsupported function");
        return false;
    }
    fprintf(a->out, "%s(", a->fname[fi]);
    AstNode *fn = &a->ast->nodes[a->funcs[fi]];
    for (uint32_t i = 0; i < n->as.call.args.count; i++) {
        NodeId aid = a->ast->extra[n->as.call.args.start + i];
        AstNode *arg = &a->ast->nodes[aid];
        AotType t;
        AotType want = AOT_BAD;
        if (i < fn->as.func.params.count) {
            NodeId pid = a->ast->extra[fn->as.func.params.start + i];
            want = aot_type(a, a->ast->nodes[pid].as.param.type);
        }
        if (i) fputs(", ", a->out);
        if (want != AOT_BAD) {
            if (!aot_expr_as(a, arg->as.arg.value, want, &t)) return false;
        } else if (!aot_expr(a, arg->as.arg.value, &t)) return false;
    }
    fputc(')', a->out);
    *type = a->fret[fi];
    return true;
}
