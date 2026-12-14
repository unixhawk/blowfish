#include <stdio.h>
#include <string.h>

#include "aot.h"

AotType aot_thread_method_type(Aot *a, AstNode *call, AotType ot, bool *ok) {
    AstNode *callee = &a->ast->nodes[call->as.call.callee];
    uint32_t len = 0;
    const char *name = ast_str(a->ast, callee->as.member.name, &len);
    if (len == 4 && memcmp(name, "join", 4) == 0) {
        return aot_thread_ret(ot);
    }
    *ok = false;
    return AOT_BAD;
}

bool aot_thread_method_call(Aot *a, AstNode *call, AotType *type,
                            bool *handled) {
    *handled = false;
    AstNode *callee = &a->ast->nodes[call->as.call.callee];
    if (callee->kind != N_MEMBER) return true;
    bool ok = true;
    AotType ot = aot_infer(a, callee->as.member.object, &ok);
    if (!ok || !aot_is_thread(ot)) return true;
    *handled = true;
    uint32_t len = 0;
    const char *name = ast_str(a->ast, callee->as.member.name, &len);
    if (len != 4 || memcmp(name, "join", 4) != 0) {
        aot_error(a, call->span, "unknown thread method");
        return false;
    }
    if (call->as.call.args.count != 0) {
        aot_error(a, call->span, "thread.join takes no arguments");
        return false;
    }
    AstNode *obj = &a->ast->nodes[callee->as.member.object];
    if (obj->kind != N_IDENT) {
        aot_error(a, call->span, "AOT thread calls require a local receiver");
        return false;
    }
    AotSym *s = aot_find(a, obj->as.ident.name);
    if (!s) return false;
    AotType rt = aot_thread_ret(ot);
    if (rt == AOT_VOID) {
        fprintf(a->out, "(void)aot_thread_join(%s)", s->cname);
        *type = AOT_VOID;
        return true;
    }
    const char *get = rt == AOT_BOOL ? "aot_unbox_bool" :
                      rt == AOT_FLOAT ? "aot_unbox_f64" :
                      rt == AOT_STRING ? "aot_unbox_str" : "aot_unbox_i64";
    fprintf(a->out, "%s(aot_thread_join(%s))", get, s->cname);
    *type = rt;
    return true;
}
