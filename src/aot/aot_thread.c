#include <stdio.h>
#include <string.h>

#include "aot.h"

bool aot_is_thread(AotType t) {
    return (int)t >= AOT_THREAD_BASE &&
           (int)t <= AOT_THREAD_BASE + (int)AOT_VOID;
}

AotType aot_thread_of(AotType ret) {
    return (AotType)(AOT_THREAD_BASE + (int)ret);
}

AotType aot_thread_ret(AotType t) {
    return (AotType)((int)t - AOT_THREAD_BASE);
}

static bool supported(AotType t) {
    return t == AOT_INT || t == AOT_BOOL || t == AOT_FLOAT ||
           t == AOT_STRING || t == AOT_CHAN || t == AOT_SHARED || t == AOT_VOID;
}

static const char *box_fn(AotType t) {
    if (t == AOT_BOOL) return "aot_box_bool";
    if (t == AOT_FLOAT) return "aot_box_f64";
    if (t == AOT_STRING) return "aot_box_str";
    if (t == AOT_CHAN) return "aot_box_chan";
    if (t == AOT_SHARED) return "aot_box_shared";
    return "aot_box_i64";
}

void aot_emit_thread_support(Aot *a) {
    fputs(
        "#include <pthread.h>\n"
        "typedef struct AotDyn { int tag; int64_t i; double f; bool b; const char *s; void *p; } AotDyn;\n"
        "typedef struct AotThread {\n"
        "    pthread_t tid; AotDyn *args; uint32_t argc;\n"
        "    AotDyn result; bool started, joined;\n"
        "    struct AotThread *next;\n"
        "} AotThread;\n"
        "static AotThread *aot_threads;\n"
        "static pthread_mutex_t aot_threads_lock = PTHREAD_MUTEX_INITIALIZER;\n"
        "static AotDyn aot_box_i64(int64_t v) { AotDyn d; memset(&d,0,sizeof d); d.tag=1; d.i=v; return d; }\n"
        "static AotDyn aot_box_bool(bool v) { AotDyn d; memset(&d,0,sizeof d); d.tag=2; d.b=v; return d; }\n"
        "static AotDyn aot_box_f64(double v) { AotDyn d; memset(&d,0,sizeof d); d.tag=3; d.f=v; return d; }\n"
        "static AotDyn aot_box_str(const char *v) { AotDyn d; memset(&d,0,sizeof d); d.tag=4; d.s=v; return d; }\n"
        "static AotDyn aot_box_chan(void *v) { AotDyn d; memset(&d,0,sizeof d); d.tag=5; d.p=v; return d; }\n"
        "static AotDyn aot_box_shared(void *v) { AotDyn d; memset(&d,0,sizeof d); d.tag=6; d.p=v; return d; }\n"
        "static int64_t aot_unbox_i64(AotDyn d) { if (d.tag != 1) aot_throw(\"thread argument type mismatch\"); return d.i; }\n"
        "static bool aot_unbox_bool(AotDyn d) { if (d.tag != 2) aot_throw(\"thread argument type mismatch\"); return d.b; }\n"
        "static double aot_unbox_f64(AotDyn d) { if (d.tag != 3) aot_throw(\"thread argument type mismatch\"); return d.f; }\n"
        "static const char *aot_unbox_str(AotDyn d) { if (d.tag != 4) aot_throw(\"thread argument type mismatch\"); return d.s; }\n"
        "static void *aot_unbox_chan(AotDyn d) { if (d.tag != 5) aot_throw(\"thread argument type mismatch\"); return d.p; }\n"
        "static void *aot_unbox_shared(AotDyn d) { if (d.tag != 6) aot_throw(\"thread argument type mismatch\"); return d.p; }\n"
        "static AotThread *aot_thread_start(void *(*fn)(void *), AotDyn *args, uint32_t n) {\n"
        "    AotThread *t = (AotThread *)aot_alloc(sizeof *t); memset(t, 0, sizeof *t);\n"
        "    t->argc = n;\n"
        "    if (n) { t->args = (AotDyn *)aot_alloc(n * sizeof(AotDyn));\n"
        "        memcpy(t->args, args, n * sizeof(AotDyn)); }\n"
        "    if (pthread_create(&t->tid, NULL, fn, t) != 0) aot_throw(\"thread start failed\");\n"
        "    pthread_mutex_lock(&aot_threads_lock);\n"
        "    t->started = true; t->next = aot_threads; aot_threads = t;\n"
        "    pthread_mutex_unlock(&aot_threads_lock);\n"
        "    return t;\n"
        "}\n"
        "static AotDyn aot_thread_join(AotThread *t) {\n"
        "    if (!t->joined) { pthread_join(t->tid, NULL); t->joined = true; }\n"
        "    return t->result;\n"
        "}\n"
        "static void aot_threads_join_all(void) {\n"
        "    for (;;) {\n"
        "        AotThread *t = NULL;\n"
        "        pthread_mutex_lock(&aot_threads_lock);\n"
        "        for (AotThread *c = aot_threads; c; c = c->next)\n"
        "            if (c->started && !c->joined) { t = c; break; }\n"
        "        pthread_mutex_unlock(&aot_threads_lock);\n"
        "        if (!t) break;\n"
        "        pthread_join(t->tid, NULL); t->joined = true;\n"
        "    }\n"
        "}\n"
        "static void aot_dyn_print(AotDyn d) {\n"
        "    if (d.tag == 1) printf(\"%lld\", (long long)d.i);\n"
        "    else if (d.tag == 2) printf(\"%s\", d.b ? \"true\" : \"false\");\n"
        "    else if (d.tag == 3) printf(\"%g\", d.f);\n"
        "    else if (d.tag == 4) printf(\"%s\", d.s);\n"
        "    else printf(\"nil\");\n"
        "}\n\n", a->out);
}

void aot_emit_thread_wrappers(Aot *a) {
    for (uint32_t fi = 0; fi < a->nfuncs; fi++) {
        AstNode *f = &a->ast->nodes[a->funcs[fi]];
        AotType rt = a->fret[fi];
        bool ok = supported(rt);
        for (uint32_t p = 0; p < f->as.func.params.count && ok; p++) {
            NodeId pid = a->ast->extra[f->as.func.params.start + p];
            AotType pt = aot_type(a, a->ast->nodes[pid].as.param.type);
            if (!supported(pt)) ok = false;
        }
        if (!ok) continue;
        fprintf(a->out, "static void *tw%u(void *p) {\n", fi);
        fputs("    AotThread *t = (AotThread *)p;\n", a->out);
        for (uint32_t p = 0; p < f->as.func.params.count; p++) {
            NodeId pid = a->ast->extra[f->as.func.params.start + p];
            AotType pt = aot_type(a, a->ast->nodes[pid].as.param.type);
            const char *get = pt == AOT_BOOL ? "aot_unbox_bool" :
                              pt == AOT_FLOAT ? "aot_unbox_f64" :
                              pt == AOT_STRING ? "aot_unbox_str" :
                              pt == AOT_CHAN ? "aot_unbox_chan" :
                              pt == AOT_SHARED ? "aot_unbox_shared" : "aot_unbox_i64";
            fprintf(a->out, "    %s a%u = %s(t->args[%u]);\n",
                    aot_ctype(a, pt), p, get, p);
        }
        fprintf(a->out, "    ");
        if (rt != AOT_VOID) fprintf(a->out, "t->result = %s(", box_fn(rt));
        fprintf(a->out, "fn%u(", fi);
        for (uint32_t p = 0; p < f->as.func.params.count; p++) {
            fprintf(a->out, "%sa%u", p ? ", " : "", p);
        }
        fputs(rt == AOT_VOID ? ");\n" : "));\n", a->out);
        if (rt == AOT_VOID) {
            fputs("    t->result = aot_box_i64(0);\n", a->out);
        }
        fputs("    return NULL;\n}\n\n", a->out);
    }
}

bool aot_thread_expr(Aot *a, AstNode *n, AotType *type) {
    AstNode *op = &a->ast->nodes[n->as.unary.operand];
    if (op->kind != N_CALL) {
        aot_error(a, n->span, "AOT thread expects a named function call");
        return false;
    }
    AstNode *callee = &a->ast->nodes[op->as.call.callee];
    if (callee->kind != N_IDENT) {
        aot_error(a, n->span, "AOT thread expects a named function");
        return false;
    }
    int fi = aot_find_func(a, callee->as.ident.name);
    if (fi < 0) {
        aot_error(a, n->span, "unknown thread function");
        return false;
    }
    AstNode *f = &a->ast->nodes[a->funcs[fi]];
    AotType rt = a->fret[fi];
    if (!supported(rt)) {
        aot_error(a, n->span, "unsupported thread return type");
        return false;
    }
    if (op->as.call.args.count != f->as.func.params.count) {
        aot_error(a, n->span, "thread argument count mismatch");
        return false;
    }
    fprintf(a->out, "aot_thread_start(tw%u, ", fi);
    if (op->as.call.args.count == 0) {
        fputs("NULL, 0)", a->out);
    } else {
        fputs("(AotDyn[]){", a->out);
        for (uint32_t i = 0; i < op->as.call.args.count; i++) {
            NodeId aid = a->ast->extra[op->as.call.args.start + i];
            NodeId eid = a->ast->nodes[aid].as.arg.value;
            NodeId pid = a->ast->extra[f->as.func.params.start + i];
            AotType pt = aot_type(a, a->ast->nodes[pid].as.param.type);
            AotType at;
            if (!supported(pt)) {
                aot_error(a, n->span, "unsupported thread parameter type");
                return false;
            }
            if (i) fputs(", ", a->out);
            fprintf(a->out, "%s(", box_fn(pt));
            if (!aot_expr(a, eid, &at)) return false;
            fputc(')', a->out);
        }
        fprintf(a->out, "}, %u)", op->as.call.args.count);
    }
    *type = aot_thread_of(rt);
    return true;
}
