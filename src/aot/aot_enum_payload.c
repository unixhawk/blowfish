#include <stdio.h>

#include "aot.h"

AotType aot_enum_call_type(Aot *a, AstNode *call) {
    if (call->kind != N_CALL) return AOT_BAD;
    AstNode *callee = &a->ast->nodes[call->as.call.callee];
    if (callee->kind != N_MEMBER) return AOT_BAD;
    AstNode *obj = &a->ast->nodes[callee->as.member.object];
    if (obj->kind != N_IDENT) return AOT_BAD;
    AotEnum *e = aot_find_enum(a, obj->as.ident.name);
    return e ? aot_enum_type(a, e) : AOT_BAD;
}

static bool payload_matches(AotType pt, AotType at) {
    if (pt == AOT_STRING) return at == AOT_STRING;
    if (pt == AOT_FLOAT) return at == AOT_FLOAT || at == AOT_INT;
    if (pt == AOT_BOOL) return at == AOT_BOOL || at == AOT_INT;
    return at == AOT_INT || at == AOT_BOOL;
}

bool aot_enum_construct(Aot *a, AstNode *call, AotType *type, bool *handled) {
    *handled = false;
    AstNode *callee = &a->ast->nodes[call->as.call.callee];
    if (callee->kind != N_MEMBER) return true;
    AstNode *obj = &a->ast->nodes[callee->as.member.object];
    if (obj->kind != N_IDENT) return true;
    AotEnum *e = aot_find_enum(a, obj->as.ident.name);
    if (!e) return true;

    *handled = true;
    int vi = aot_enum_variant(e, callee->as.member.name);
    if (vi < 0) {
        aot_error(a, callee->span, "unknown enum variant");
        return false;
    }
    if (!e->has_payload[vi]) {
        aot_error(a, call->span, "enum variant has no payload");
        return false;
    }
    if (call->as.call.args.count != 1) {
        aot_error(a, call->span, "payload variant takes one value");
        return false;
    }

    NodeId aid = a->ast->extra[call->as.call.args.start];
    NodeId eid = a->ast->nodes[aid].as.arg.value;
    bool ok = false;
    AotType at = aot_infer(a, eid, &ok);
    AotType pt = e->ptype[vi];
    if (!ok || !payload_matches(pt, at)) {
        aot_error(a, a->ast->nodes[eid].span,
                  "enum payload type does not match the variant");
        return false;
    }

    fprintf(a->out, "((AotEnumVal){ .tag = %lld, .%s = ",
            (long long)e->tag[vi], aot_enum_payload_field(pt));
    if (!aot_expr(a, eid, &at)) return false;
    fputs(" })", a->out);
    *type = aot_enum_type(a, e);
    return true;
}
