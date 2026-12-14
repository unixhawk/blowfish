#include <stdio.h>
#include <string.h>

#include "aot.h"

static bool name_is(Aot *a, StrId id, const char *s) {
    uint32_t len = 0;
    const char *n = ast_str(a->ast, id, &len);
    size_t m = strlen(s);
    return len == m && memcmp(n, s, m) == 0;
}

static bool emit_key_arg(Aot *a, AstNode *call, AotType kt) {
    if (call->as.call.args.count != 1) {
        aot_error(a, call->span, "AOT map method expects one key");
        return false;
    }
    NodeId aid = a->ast->extra[call->as.call.args.start];
    NodeId eid = a->ast->nodes[aid].as.arg.value;
    bool ok = true;
    AotType t = aot_infer(a, eid, &ok);
    if (!ok || t != kt) {
        aot_error(a, a->ast->nodes[eid].span, "AOT map key type mismatch");
        return false;
    }
    const char *fn = kt == AOT_INT ? "aot_key_i64" :
                     kt == AOT_BOOL ? "aot_key_bool" : "aot_key_str";
    fprintf(a->out, "%s(", fn);
    AotType et;
    if (!aot_expr(a, eid, &et)) return false;
    fputc(')', a->out);
    return true;
}

AotType aot_map_method_type(Aot *a, AstNode *call, AotType ot, bool *ok) {
    AstNode *callee = &a->ast->nodes[call->as.call.callee];
    StrId name = callee->as.member.name;
    if (name_is(a, name, "has")) return AOT_BOOL;
    if (name_is(a, name, "delete")) return AOT_VOID;
    if (name_is(a, name, "keys")) return aot_list_of(aot_map_key_elem(ot));
    if (name_is(a, name, "values")) {
        AotType lt = aot_list_of(aot_map_value(ot));
        if (lt == AOT_BAD) { *ok = false; return AOT_BAD; }
        return lt;
    }
    *ok = false;
    return AOT_BAD;
}

bool aot_map_call(Aot *a, AstNode *call, AotType *type, bool *handled) {
    *handled = false;
    if (call->kind != N_CALL) return true;
    AstNode *callee = &a->ast->nodes[call->as.call.callee];
    if (callee->kind != N_MEMBER) return true;
    bool ok = true;
    AotType ot = aot_infer(a, callee->as.member.object, &ok);
    if (!ok || !aot_is_map(ot)) return true;
    *handled = true;
    StrId name = callee->as.member.name;
    AotType kt = aot_map_key_elem(ot);
    AotType mot;
    if (name_is(a, name, "has") || name_is(a, name, "delete")) {
        fprintf(a->out, "%s(",
                name_is(a, name, "has") ? "aot_map_has" : "aot_map_del");
        if (!aot_map_obj_expr(a, callee->as.member.object, &mot)) return false;
        fputs(", ", a->out);
        if (!emit_key_arg(a, call, kt)) return false;
        fputc(')', a->out);
        *type = name_is(a, name, "has") ? AOT_BOOL : AOT_VOID;
        return true;
    }
    if (call->as.call.args.count != 0) {
        aot_error(a, call->span, "AOT map method takes no arguments");
        return false;
    }
    if (name_is(a, name, "keys")) {
        fputs("aot_map_keys(", a->out);
        if (!aot_map_obj_expr(a, callee->as.member.object, &mot)) return false;
        fprintf(a->out, ", sizeof(%s))", aot_ctype(a, kt));
        *type = aot_list_of(kt);
        return true;
    }
    if (name_is(a, name, "values")) {
        AotType lt = aot_list_of(aot_map_value(ot));
        if (lt == AOT_BAD) {
            aot_error(a, call->span, "AOT values() needs a primitive map");
            return false;
        }
        fputs("aot_map_values(", a->out);
        if (!aot_map_obj_expr(a, callee->as.member.object, &mot)) return false;
        fputc(')', a->out);
        *type = lt;
        return true;
    }
    aot_error(a, call->span, "unknown AOT map method");
    return false;
}
