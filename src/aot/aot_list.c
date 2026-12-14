#include <string.h>

#include "aot.h"

bool aot_list_literal(Aot *a, AstNode *n, AotType *type) {
    if (n->as.list.items.count == 0) {
        aot_error(a, n->span, "empty list has no AOT element type");
        return false;
    }
    fputs("aot_list_lit((int64_t[]){", a->out);
    for (uint32_t i = 0; i < n->as.list.items.count; i++) {
        NodeId xid = a->ast->extra[n->as.list.items.start + i];
        AotType et;
        if (i) fputs(", ", a->out);
        if (!aot_expr(a, xid, &et)) return false;
        if (et != AOT_INT) {
            aot_error(a, n->span, "AOT lists currently hold integers only");
            return false;
        }
    }
    fprintf(a->out, "}, %u)", n->as.list.items.count);
    *type = AOT_LIST_INT;
    return true;
}

bool aot_index_expr(Aot *a, AstNode *n, AotType *type) {
    bool ok = true;
    AotType ot = aot_infer(a, n->as.index.object, &ok);
    if (!ok || ot != AOT_LIST_INT) {
        aot_error(a, n->span, "AOT indexing supports integer lists only");
        return false;
    }
    AstNode *obj = &a->ast->nodes[n->as.index.object];
    if (obj->kind != N_IDENT) {
        aot_error(a, n->span, "AOT list indexing requires a local list");
        return false;
    }
    AotSym *s = aot_find(a, obj->as.ident.name);
    if (!s) return false;
    fprintf(a->out, "(%s.data[", s->cname);
    AotType it;
    if (!aot_expr(a, n->as.index.index, &it)) return false;
    fputs("])", a->out);
    *type = AOT_INT;
    return true;
}

static bool name_is(Aot *a, StrId id, const char *s) {
    uint32_t len = 0;
    const char *n = ast_str(a->ast, id, &len);
    size_t m = strlen(s);
    return len == m && memcmp(n, s, m) == 0;
}

bool aot_list_push_call(Aot *a, AstNode *call, bool *handled) {
    *handled = false;
    if (call->kind != N_CALL) return true;
    AstNode *c = &a->ast->nodes[call->as.call.callee];
    if (c->kind != N_MEMBER || !name_is(a, c->as.member.name, "push")) return true;
    *handled = true;
    AstNode *obj = &a->ast->nodes[c->as.member.object];
    if (obj->kind != N_IDENT) {
        aot_error(a, call->span, "AOT push requires a local list");
        return false;
    }
    AotSym *s = aot_find(a, obj->as.ident.name);
    if (!s || s->type != AOT_LIST_INT || call->as.call.args.count != 1) {
        aot_error(a, call->span, "AOT push expects list.push(int)");
        return false;
    }
    NodeId aid = a->ast->extra[call->as.call.args.start];
    AstNode *arg = &a->ast->nodes[aid];
    AotType at;
    fprintf(a->out, "    aot_list_push(&%s, ", s->cname);
    if (!aot_expr(a, arg->as.arg.value, &at)) return false;
    if (at != AOT_INT) {
        aot_error(a, call->span, "AOT push expects an integer");
        return false;
    }
    fputs(");\n", a->out);
    return true;
}

bool aot_index_assign(Aot *a, AstNode *assign, bool *handled) {
    *handled = false;
    AstNode *t = &a->ast->nodes[assign->as.assign.target];
    if (t->kind != N_INDEX) return true;
    *handled = true;
    AstNode *obj = &a->ast->nodes[t->as.index.object];
    if (obj->kind != N_IDENT) {
        aot_error(a, t->span, "AOT index assignment requires a local list");
        return false;
    }
    AotSym *s = aot_find(a, obj->as.ident.name);
    if (!s || s->type != AOT_LIST_INT) {
        aot_error(a, t->span, "AOT index assignment supports integer lists only");
        return false;
    }
    fprintf(a->out, "    %s.data[", s->cname);
    AotType it;
    if (!aot_expr(a, t->as.index.index, &it)) return false;
    fputs("] = ", a->out);
    AotType vt;
    if (!aot_expr(a, assign->as.assign.value, &vt)) return false;
    fputs(";\n", a->out);
    return vt == AOT_INT;
}
