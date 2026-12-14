#include <stdio.h>
#include <string.h>

#include "aot.h"

/*
 * AOT select subset: a literal list of receive cases (channel local or
 * {ch: c}), an optional default, and an optional timeout. The result is the
 * typed AotSelect handle instead of the VM's heterogeneous [index, value]
 * list; index 0 is the int case index and index 1 is the AotDyn value.
 */

static bool name_is(Aot *a, StrId id, const char *s) {
    uint32_t len = 0;
    const char *n = ast_str(a->ast, id, &len);
    size_t m = strlen(s);
    return len == m && memcmp(n, s, m) == 0;
}

bool aot_select_name(Aot *a, StrId id) {
    return name_is(a, id, "select");
}

static bool map_key_is(Aot *a, AstNode *entry, const char *s) {
    AstNode *k = &a->ast->nodes[entry->as.map_entry.key];
    return k->kind == N_STRING && name_is(a, k->as.literal.text, s);
}

AotType aot_select_index_type(Aot *a, NodeId index) {
    AstNode *n = &a->ast->nodes[index];
    if (n->kind != N_INT) return AOT_BAD;
    uint32_t len = 0;
    const char *s = ast_str(a->ast, n->as.literal.text, &len);
    if (len == 1 && s[0] == '0') return AOT_INT;
    if (len == 1 && s[0] == '1') return AOT_DYN;
    return AOT_BAD;
}

static bool channel_case(Aot *a, NodeId id, const char **cname) {
    AstNode *n = &a->ast->nodes[id];
    if (n->kind != N_IDENT) {
        aot_error(a, n->span,
                  "AOT select channel cases require a local channel");
        return false;
    }
    AotSym *s = aot_find(a, n->as.ident.name);
    if (!s || !aot_is_chan(s->type)) {
        aot_error(a, n->span,
                  "AOT select channel cases require a local channel");
        return false;
    }
    *cname = s->cname;
    return true;
}

static bool select_case(Aot *a, NodeId item, const char **cname,
                        bool *is_default) {
    *cname = NULL;
    *is_default = false;
    AstNode *it = &a->ast->nodes[item];
    if (it->kind == N_IDENT) return channel_case(a, item, cname);
    if (it->kind != N_MAP) {
        aot_error(a, it->span,
                  "AOT select cases must be channels or {ch: c} maps");
        return false;
    }
    bool has_ch = false, has_send = false, has_def = false;
    NodeId ch = BLOW_NONE;
    for (uint32_t i = 0; i < it->as.map.entries.count; i++) {
        NodeId eid = a->ast->extra[it->as.map.entries.start + i];
        AstNode *e = &a->ast->nodes[eid];
        if (map_key_is(a, e, "ch")) {
            has_ch = true;
            ch = e->as.map_entry.value;
        } else if (map_key_is(a, e, "send")) {
            has_send = true;
        } else if (map_key_is(a, e, "default")) {
            NodeId vid = e->as.map_entry.value;
            AstNode *v = &a->ast->nodes[vid];
            if (v->kind != N_BOOL || !v->as.literal.boolean) {
                aot_error(a, v->span,
                          "AOT select default case must be {default: true}");
                return false;
            }
            has_def = true;
        } else {
            aot_error(a, e->span,
                      "unknown AOT select case field (use `ch`, `send` or `default`)");
            return false;
        }
    }
    if (has_send) {
        aot_error(a, it->span, "AOT select does not support send cases");
        return false;
    }
    if (has_def) {
        if (has_ch) {
            aot_error(a, it->span,
                      "a default select case cannot name a channel");
            return false;
        }
        *is_default = true;
        return true;
    }
    if (!has_ch) {
        aot_error(a, it->span, "select case needs a channel in `ch`");
        return false;
    }
    return channel_case(a, ch, cname);
}

bool aot_select_call(Aot *a, AstNode *call, AotType *type, bool *handled) {
    *handled = false;
    AstNode *callee = &a->ast->nodes[call->as.call.callee];
    if (callee->kind != N_IDENT ||
        !aot_select_name(a, callee->as.ident.name)) {
        return true;
    }
    *handled = true;
    if (call->as.call.args.count != 1 && call->as.call.args.count != 2) {
        aot_error(a, call->span,
                  "select expects a cases list and an optional timeout");
        return false;
    }
    NodeId aid = a->ast->extra[call->as.call.args.start];
    AstNode *cases = &a->ast->nodes[a->ast->nodes[aid].as.arg.value];
    if (cases->kind != N_LIST) {
        aot_error(a, call->span,
                  "AOT select expects a literal list of receive cases");
        return false;
    }
    if (cases->as.list.items.count == 0) {
        aot_error(a, call->span, "AOT select needs at least one case");
        return false;
    }
    bool timed = call->as.call.args.count == 2;
    NodeId timeout = BLOW_NONE;
    if (timed) {
        NodeId tid = a->ast->extra[call->as.call.args.start + 1];
        timeout = a->ast->nodes[tid].as.arg.value;
        bool ok = false;
        AotType tt = aot_infer(a, timeout, &ok);
        if (!ok || (tt != AOT_INT && tt != AOT_DYN)) {
            aot_error(a, a->ast->nodes[timeout].span,
                      "select timeout must be a non-negative integer");
            return false;
        }
    }
    int64_t def_idx = -1;
    fputs("aot_select((AotChan *[]){", a->out);
    for (uint32_t i = 0; i < cases->as.list.items.count; i++) {
        NodeId item = a->ast->extra[cases->as.list.items.start + i];
        const char *cname = NULL;
        bool is_default = false;
        if (i) fputs(", ", a->out);
        if (!select_case(a, item, &cname, &is_default)) return false;
        if (is_default) {
            if (def_idx >= 0) {
                aot_error(a, a->ast->nodes[item].span,
                          "AOT select accepts at most one default case");
                return false;
            }
            def_idx = (int64_t)i;
            fputs("NULL", a->out);
        } else {
            fputs(cname, a->out);
        }
    }
    fprintf(a->out, "}, %u, %s, ", cases->as.list.items.count,
            timed ? "true" : "false");
    if (timed) {
        AotType ot;
        if (!aot_expr_as(a, timeout, AOT_INT, &ot)) return false;
    } else {
        fputc('0', a->out);
    }
    fprintf(a->out, ", %lld)", (long long)def_idx);
    *type = AOT_SELECT;
    return true;
}
