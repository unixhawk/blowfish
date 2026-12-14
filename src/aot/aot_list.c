#include <string.h>

#include "aot.h"

bool aot_list_literal(Aot *a, AstNode *n, AotType *type) {
    if (n->kind == N_MAP) return aot_map_literal(a, n, type);
    if (n->as.list.items.count == 0) {
        aot_error(a, n->span, "empty list has no AOT element type");
        return false;
    }
    bool ok = true;
    AotType et = aot_infer(a, a->ast->extra[n->as.list.items.start], &ok);
    if (!ok || aot_is_list(et) || aot_is_map(et) || aot_is_class(et) ||
        aot_is_enum(et) || et == AOT_VOID || et == AOT_BAD) {
        aot_error(a, n->span, "AOT lists require primitive or string elements");
        return false;
    }
    fprintf(a->out, "aot_list_lit((%s[]){", aot_ctype(a, et));
    for (uint32_t i = 0; i < n->as.list.items.count; i++) {
        NodeId xid = a->ast->extra[n->as.list.items.start + i];
        AotType xt;
        if (i) fputs(", ", a->out);
        if (!aot_expr(a, xid, &xt)) return false;
        if (xt != et) {
            aot_error(a, n->span, "AOT list elements must have one type");
            return false;
        }
    }
    fprintf(a->out, "}, %u, sizeof(%s))", n->as.list.items.count,
            aot_ctype(a, et));
    *type = aot_list_of(et);
    return true;
}

bool aot_index_expr(Aot *a, AstNode *n, AotType *type) {
    bool ok = true;
    AotType ot = aot_infer(a, n->as.index.object, &ok);
    if (!ok) {
        aot_error(a, n->span, "unsupported AOT index object");
        return false;
    }
    if (ot == AOT_SELECT) {
        AotType et = aot_select_index_type(a, n->as.index.index);
        if (et == AOT_BAD) {
            aot_error(a, n->span,
                      "AOT select result index must be 0 (index) or 1 (value)");
            return false;
        }
        fprintf(a->out, et == AOT_INT ? "aot_select_index("
                                      : "aot_select_value(");
        AotType ot2;
        if (!aot_expr(a, n->as.index.object, &ot2)) return false;
        fputc(')', a->out);
        *type = et;
        return true;
    }
    if (aot_is_map(ot)) return aot_map_index_expr(a, n, ot, type);
    if (!aot_is_list(ot)) {
        aot_error(a, n->span, "AOT indexing supports lists and maps");
        return false;
    }
    AstNode *obj = &a->ast->nodes[n->as.index.object];
    if (obj->kind != N_IDENT) {
        aot_error(a, n->span, "AOT list indexing requires a local list");
        return false;
    }
    AotSym *s = aot_find(a, obj->as.ident.name);
    if (!s) return false;
    AotType et = aot_list_elem(ot);
    fprintf(a->out, "(*(%s *)aot_list_at(%s, ", aot_ctype(a, et), s->cname);
    AotType it;
    if (!aot_expr(a, n->as.index.index, &it)) return false;
    fputs("))", a->out);
    *type = et;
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
    if (!s || !aot_is_list(s->type) || call->as.call.args.count != 1) {
        aot_error(a, call->span, "AOT push expects list.push(value)");
        return false;
    }
    AotType et = aot_list_elem(s->type);
    NodeId aid = a->ast->extra[call->as.call.args.start];
    AstNode *arg = &a->ast->nodes[aid];
    AotType at;
    fprintf(a->out, "    { %s pv = ", aot_ctype(a, et));
    if (!aot_expr(a, arg->as.arg.value, &at)) return false;
    if (at != et) {
        aot_error(a, call->span, "AOT push element type mismatch");
        return false;
    }
    fprintf(a->out, "; aot_list_push(%s, &pv); }\n", s->cname);
    return true;
}

bool aot_index_assign(Aot *a, AstNode *assign, bool *handled) {
    *handled = false;
    AstNode *t = &a->ast->nodes[assign->as.assign.target];
    if (t->kind != N_INDEX) return true;
    *handled = true;
    AstNode *obj = &a->ast->nodes[t->as.index.object];
    bool ok = true;
    AotType ot = aot_infer(a, t->as.index.object, &ok);
    if (ok && aot_is_map(ot)) {
        return aot_map_index_assign(a, assign, ot, t->as.index.object);
    }
    if (obj->kind != N_IDENT) {
        aot_error(a, t->span, "AOT index assignment requires a local list");
        return false;
    }
    AotSym *s = aot_find(a, obj->as.ident.name);
    if (!s) {
        aot_error(a, t->span, "unknown local in AOT core");
        return false;
    }
    if (!aot_is_list(s->type)) {
        aot_error(a, t->span, "AOT index assignment supports lists and maps");
        return false;
    }
    AotType et = aot_list_elem(s->type);
    fprintf(a->out, "    *(%s *)aot_list_at(%s, ", aot_ctype(a, et), s->cname);
    AotType it;
    if (!aot_expr(a, t->as.index.index, &it)) return false;
    fputs(") = ", a->out);
    AotType vt;
    if (!aot_expr(a, assign->as.assign.value, &vt)) return false;
    fputs(";\n", a->out);
    return vt == et;
}
