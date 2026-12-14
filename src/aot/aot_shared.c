#include <stdio.h>
#include <string.h>

#include "aot.h"

static bool name_is(Aot *a, StrId id, const char *s) {
    uint32_t len = 0;
    const char *n = ast_str(a->ast, id, &len);
    size_t m = strlen(s);
    return len == m && memcmp(n, s, m) == 0;
}

static bool supported(AotType t) {
    return t == AOT_INT || t == AOT_BOOL || t == AOT_FLOAT ||
           t == AOT_STRING;
}

bool aot_is_shared(AotType t) { return t == AOT_SHARED; }

AotType aot_shared_type_of(Aot *a, AstNode *call) {
    AstNode *callee = &a->ast->nodes[call->as.call.callee];
    if (callee->kind != N_IDENT || !name_is(a, callee->as.ident.name, "Shared")) {
        return AOT_BAD;
    }
    if (call->as.call.args.count != 1) return AOT_BAD;
    NodeId aid = a->ast->extra[call->as.call.args.start];
    NodeId eid = a->ast->nodes[aid].as.arg.value;
    bool ok = false;
    AotType at = aot_infer(a, eid, &ok);
    if (!ok || !(supported(at) || at == AOT_CHAN || at == AOT_SHARED)) {
        return AOT_BAD;
    }
    return AOT_SHARED;
}

bool aot_shared_call(Aot *a, AstNode *call, AotType *type, bool *handled) {
    *handled = false;
    if (aot_shared_type_of(a, call) == AOT_BAD) {
        AstNode *callee = &a->ast->nodes[call->as.call.callee];
        if (callee->kind == N_IDENT && name_is(a, callee->as.ident.name, "Shared")) {
            aot_error(a, call->span, "Shared(value) expects a supported value");
            *handled = true;
            return false;
        }
        return true;
    }
    *handled = true;
    NodeId aid = a->ast->extra[call->as.call.args.start];
    NodeId eid = a->ast->nodes[aid].as.arg.value;
    AotType at;
    fputs("aot_shared_new(", a->out);
    if (!aot_expr_as(a, eid, AOT_DYN, &at)) return false;
    fputc(')', a->out);
    *type = AOT_SHARED;
    return true;
}

AotType aot_shared_method_type(Aot *a, AstNode *call, AotType ot, bool *ok) {
    AstNode *callee = &a->ast->nodes[call->as.call.callee];
    if (name_is(a, callee->as.member.name, "get")) return AOT_DYN;
    if (name_is(a, callee->as.member.name, "set") ||
        name_is(a, callee->as.member.name, "add")) {
        return AOT_VOID;
    }
    if (name_is(a, callee->as.member.name, "lock")) {
        if (call->as.call.args.count != 1) { *ok = false; return AOT_BAD; }
        NodeId aid = a->ast->extra[call->as.call.args.start];
        NodeId eid = a->ast->nodes[aid].as.arg.value;
        bool fok = false;
        AotType ft = aot_infer(a, eid, &fok);
        if (!fok || !aot_is_func(ft)) { *ok = false; return AOT_BAD; }
        AotSig *sig = aot_sig(a, ft);
        if (!sig || sig->nparams != 1 || sig->ret != sig->pt[0]) {
            *ok = false;
            return AOT_BAD;
        }
        return sig->ret;
    }
    (void)ot;
    *ok = false;
    return AOT_BAD;
}

bool aot_shared_method_call(Aot *a, AstNode *call, AotType *type,
                            bool *handled) {
    *handled = false;
    AstNode *callee = &a->ast->nodes[call->as.call.callee];
    if (callee->kind != N_MEMBER) return true;
    bool ok = true;
    AotType ot = aot_infer(a, callee->as.member.object, &ok);
    if (!ok || !aot_is_shared(ot)) return true;
    *handled = true;
    AstNode *obj = &a->ast->nodes[callee->as.member.object];
    if (obj->kind != N_IDENT) {
        aot_error(a, call->span, "AOT Shared calls require a local receiver");
        return false;
    }
    AotSym *s = aot_find(a, obj->as.ident.name);
    if (!s) return false;
    StrId name = callee->as.member.name;
    if (name_is(a, name, "get")) {
        if (call->as.call.args.count != 0) {
            aot_error(a, call->span, "Shared.get takes no arguments");
            return false;
        }
        fprintf(a->out, "aot_shared_get(%s)", s->cname);
        *type = AOT_DYN;
        return true;
    }
    if (name_is(a, name, "set") || name_is(a, name, "add")) {
        if (call->as.call.args.count != 1) {
            aot_error(a, call->span, "Shared.set/add takes one value");
            return false;
        }
        NodeId aid = a->ast->extra[call->as.call.args.start];
        NodeId eid = a->ast->nodes[aid].as.arg.value;
        AotType at;
        fprintf(a->out, "%s(%s, ",
                name_is(a, name, "add") ? "aot_shared_add" : "aot_shared_set",
                s->cname);
        if (!aot_expr_as(a, eid, AOT_DYN, &at)) return false;
        fputc(')', a->out);
        *type = AOT_VOID;
        return true;
    }
    if (name_is(a, name, "lock")) {
        if (call->as.call.args.count != 1) {
            aot_error(a, call->span, "Shared.lock takes one callback");
            return false;
        }
        NodeId aid = a->ast->extra[call->as.call.args.start];
        NodeId eid = a->ast->nodes[aid].as.arg.value;
        bool fok = false;
        AotType ft = aot_infer(a, eid, &fok);
        AotSig *sig = fok && aot_is_func(ft) ? aot_sig(a, ft) : NULL;
        if (!sig || sig->nparams != 1 || sig->ret != sig->pt[0] ||
            !supported(sig->ret)) {
            aot_error(a, call->span,
                      "Shared.lock needs a (T)->T primitive/string callback");
            return false;
        }
        int si = (int)ft - AOT_FUNC_BASE;
        fprintf(a->out, "aot_shared_lock_sig%d(%s, ", si, s->cname);
        AotType at;
        if (!aot_expr(a, eid, &at)) return false;
        fputc(')', a->out);
        *type = sig->ret;
        return true;
    }
    aot_error(a, call->span, "unknown Shared method");
    return false;
}
