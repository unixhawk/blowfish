#include <stdio.h>
#include <string.h>

#include "aot.h"

static bool name_is(Aot *a, StrId id, const char *s) {
    uint32_t len = 0;
    const char *n = ast_str(a->ast, id, &len);
    size_t m = strlen(s);
    return len == m && memcmp(n, s, m) == 0;
}

bool aot_is_chan(AotType t) { return t == AOT_CHAN; }

AotType aot_channel_type_of(Aot *a, AstNode *call) {
    AstNode *callee = &a->ast->nodes[call->as.call.callee];
    if (callee->kind != N_IDENT ||
        !name_is(a, callee->as.ident.name, "channel")) {
        return AOT_BAD;
    }
    if (call->as.call.args.count != 1) return AOT_BAD;
    NodeId aid = a->ast->extra[call->as.call.args.start];
    NodeId eid = a->ast->nodes[aid].as.arg.value;
    bool ok = false;
    return aot_infer(a, eid, &ok) == AOT_INT && ok ? AOT_CHAN : AOT_BAD;
}

bool aot_channel_call(Aot *a, AstNode *call, AotType *type, bool *handled) {
    *handled = false;
    AotType ct = aot_channel_type_of(a, call);
    if (ct == AOT_BAD) {
        AstNode *callee = &a->ast->nodes[call->as.call.callee];
        if (callee->kind == N_IDENT &&
            name_is(a, callee->as.ident.name, "channel")) {
            aot_error(a, call->span, "channel(cap) needs one integer");
            *handled = true;
            return false;
        }
        return true;
    }
    *handled = true;
    NodeId aid = a->ast->extra[call->as.call.args.start];
    AotType at;
    fputs("aot_chan_new(", a->out);
    if (!aot_expr(a, a->ast->nodes[aid].as.arg.value, &at)) return false;
    fputc(')', a->out);
    *type = AOT_CHAN;
    return true;
}

AotType aot_channel_method_type(Aot *a, AstNode *call, AotType ot, bool *ok) {
    AstNode *callee = &a->ast->nodes[call->as.call.callee];
    if (name_is(a, callee->as.member.name, "recv")) return AOT_DYN;
    if (name_is(a, callee->as.member.name, "send") ||
        name_is(a, callee->as.member.name, "close")) {
        return AOT_VOID;
    }
    (void)ot;
    *ok = false;
    return AOT_BAD;
}

bool aot_channel_method_call(Aot *a, AstNode *call, AotType *type,
                             bool *handled) {
    *handled = false;
    AstNode *callee = &a->ast->nodes[call->as.call.callee];
    if (callee->kind != N_MEMBER) return true;
    bool ok = true;
    AotType ot = aot_infer(a, callee->as.member.object, &ok);
    if (!ok || !aot_is_chan(ot)) return true;
    *handled = true;
    AstNode *obj = &a->ast->nodes[callee->as.member.object];
    if (obj->kind != N_IDENT) {
        aot_error(a, call->span, "AOT channel calls require a local receiver");
        return false;
    }
    AotSym *s = aot_find(a, obj->as.ident.name);
    if (!s) return false;
    if (name_is(a, callee->as.member.name, "send")) {
        if (call->as.call.args.count != 1) {
            aot_error(a, call->span, "channel.send takes one value");
            return false;
        }
        NodeId aid = a->ast->extra[call->as.call.args.start];
        NodeId eid = a->ast->nodes[aid].as.arg.value;
        AotType at;
        fprintf(a->out, "aot_chan_send(%s, ", s->cname);
        if (!aot_expr_as(a, eid, AOT_DYN, &at)) return false;
        fputc(')', a->out);
        *type = AOT_VOID;
        return true;
    }
    if (name_is(a, callee->as.member.name, "recv")) {
        if (call->as.call.args.count != 0) {
            aot_error(a, call->span, "channel.recv takes no arguments");
            return false;
        }
        fprintf(a->out, "aot_chan_recv(%s)", s->cname);
        *type = AOT_DYN;
        return true;
    }
    if (name_is(a, callee->as.member.name, "close")) {
        if (call->as.call.args.count != 0) {
            aot_error(a, call->span, "channel.close takes no arguments");
            return false;
        }
        fprintf(a->out, "aot_chan_close(%s)", s->cname);
        *type = AOT_VOID;
        return true;
    }
    aot_error(a, call->span, "unknown channel method");
    return false;
}

void aot_emit_channel_support(Aot *a) {
    fputs(
        "typedef struct AotChan {\n"
        "    pthread_mutex_t mu; pthread_cond_t ne, nf;\n"
        "    AotDyn *buf; size_t cap, head, len; bool closed;\n"
        "} AotChan;\n"
        "static AotChan *aot_chan_new(int64_t cap) {\n"
        "    if (cap < 1 || cap > 1048576) aot_throw(\"invalid channel capacity\");\n"
        "    AotChan *c = (AotChan *)aot_alloc(sizeof *c); memset(c, 0, sizeof *c);\n"
        "    c->cap = (size_t)cap; c->buf = (AotDyn *)aot_alloc(c->cap * sizeof(AotDyn));\n"
        "    pthread_mutex_init(&c->mu, NULL); pthread_cond_init(&c->ne, NULL);\n"
        "    pthread_cond_init(&c->nf, NULL); return c;\n"
        "}\n"
        "static void aot_chan_send(AotChan *c, AotDyn v) {\n"
        "    pthread_mutex_lock(&c->mu);\n"
        "    while (c->len == c->cap && !c->closed) pthread_cond_wait(&c->nf, &c->mu);\n"
        "    if (c->closed) { pthread_mutex_unlock(&c->mu); aot_throw(\"send on closed channel\"); }\n"
        "    c->buf[(c->head + c->len) % c->cap] = v; c->len++;\n"
        "    pthread_cond_signal(&c->ne); pthread_mutex_unlock(&c->mu);\n"
        "}\n"
        "static AotDyn aot_chan_recv(AotChan *c) {\n"
        "    pthread_mutex_lock(&c->mu);\n"
        "    while (c->len == 0 && !c->closed) pthread_cond_wait(&c->ne, &c->mu);\n"
        "    if (c->len == 0) { pthread_mutex_unlock(&c->mu); AotDyn d; memset(&d,0,sizeof d); return d; }\n"
        "    AotDyn v = c->buf[c->head]; c->head = (c->head + 1) % c->cap; c->len--;\n"
        "    pthread_cond_signal(&c->nf); pthread_mutex_unlock(&c->mu); return v;\n"
        "}\n"
        "static void aot_chan_close(AotChan *c) {\n"
        "    pthread_mutex_lock(&c->mu); c->closed = true;\n"
        "    pthread_cond_broadcast(&c->ne); pthread_cond_broadcast(&c->nf);\n"
        "    pthread_mutex_unlock(&c->mu);\n"
        "}\n\n", a->out);
}
