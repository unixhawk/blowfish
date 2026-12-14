#include <stdio.h>
#include <string.h>

#include "aot.h"

bool aot_is_task(AotType t) {
    return (int)t >= AOT_TASK_BASE &&
           (int)t <= AOT_TASK_BASE + (int)AOT_VOID;
}

AotType aot_task_of(AotType ret) {
    return (AotType)(AOT_TASK_BASE + (int)ret);
}

AotType aot_task_ret(AotType t) {
    return (AotType)((int)t - AOT_TASK_BASE);
}

static bool supported(AotType t) {
    return t == AOT_INT || t == AOT_BOOL || t == AOT_FLOAT ||
           t == AOT_STRING || t == AOT_CHAN || t == AOT_SHARED ||
           t == AOT_VOID;
}

static const char *box_fn(AotType t) {
    if (t == AOT_BOOL) return "aot_box_bool";
    if (t == AOT_FLOAT) return "aot_box_f64";
    if (t == AOT_STRING) return "aot_box_str";
    if (t == AOT_CHAN) return "aot_box_chan";
    if (t == AOT_SHARED) return "aot_box_shared";
    return "aot_box_i64";
}

static const char *unbox_fn(AotType t) {
    if (t == AOT_BOOL) return "aot_unbox_bool";
    if (t == AOT_FLOAT) return "aot_unbox_f64";
    if (t == AOT_STRING) return "aot_unbox_str";
    if (t == AOT_CHAN) return "aot_unbox_chan";
    if (t == AOT_SHARED) return "aot_unbox_shared";
    return "aot_unbox_i64";
}

void aot_emit_task_support(Aot *a) {
    fputs(
        "typedef struct AotTask {\n"
        "    void (*run)(void *); AotDyn *args; uint32_t argc;\n"
        "    AotDyn result; bool done;\n"
        "} AotTask;\n"
        "static AotTask *aot_task_start(void (*run)(void *), AotDyn *args, uint32_t n) {\n"
        "    AotTask *t = (AotTask *)aot_alloc(sizeof *t); memset(t, 0, sizeof *t);\n"
        "    t->run = run; t->argc = n;\n"
        "    if (n) { t->args = (AotDyn *)aot_alloc(n * sizeof(AotDyn));\n"
        "        memcpy(t->args, args, n * sizeof(AotDyn)); }\n"
        "    return t;\n"
        "}\n"
        "static AotDyn aot_task_await(AotTask *t) {\n"
        "    if (!t->done) { t->run(t); t->done = true; }\n"
        "    return t->result;\n"
        "}\n\n", a->out);
}

void aot_emit_task_wrappers(Aot *a) {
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
        fprintf(a->out, "static void tk%u(void *p) {\n", fi);
        fputs("    AotTask *t = (AotTask *)p;\n", a->out);
        for (uint32_t p = 0; p < f->as.func.params.count; p++) {
            NodeId pid = a->ast->extra[f->as.func.params.start + p];
            AotType pt = aot_type(a, a->ast->nodes[pid].as.param.type);
            fprintf(a->out, "    %s a%u = %s(t->args[%u]);\n",
                    aot_ctype(a, pt), p, unbox_fn(pt), p);
        }
        fprintf(a->out, "    ");
        if (rt != AOT_VOID) fprintf(a->out, "t->result = %s(", box_fn(rt));
        fprintf(a->out, "fn%u(", fi);
        for (uint32_t p = 0; p < f->as.func.params.count; p++) {
            fprintf(a->out, "%sa%u", p ? ", " : "", p);
        }
        fputs(rt == AOT_VOID ? ");\n" : "));\n", a->out);
        if (rt == AOT_VOID) fputs("    t->result = aot_box_i64(0);\n", a->out);
        fputs("}\n\n", a->out);
    }
}

bool aot_task_expr(Aot *a, AstNode *n, AotType *type) {
    AstNode *op = &a->ast->nodes[n->as.unary.operand];
    if (op->kind != N_CALL) {
        aot_error(a, n->span, "AOT spawn expects a named function call");
        return false;
    }
    AstNode *callee = &a->ast->nodes[op->as.call.callee];
    if (callee->kind != N_IDENT) {
        aot_error(a, n->span, "AOT spawn expects a named function");
        return false;
    }
    int fi = aot_find_func(a, callee->as.ident.name);
    if (fi < 0) {
        aot_error(a, n->span, "unknown task function");
        return false;
    }
    AstNode *f = &a->ast->nodes[a->funcs[fi]];
    AotType rt = a->fret[fi];
    if (!supported(rt)) {
        aot_error(a, n->span, "unsupported task return type");
        return false;
    }
    if (op->as.call.args.count != f->as.func.params.count) {
        aot_error(a, n->span, "task argument count mismatch");
        return false;
    }
    fprintf(a->out, "aot_task_start(tk%u, ", fi);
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
                aot_error(a, n->span, "unsupported task parameter type");
                return false;
            }
            if (i) fputs(", ", a->out);
            fprintf(a->out, "%s(", box_fn(pt));
            if (!aot_expr(a, eid, &at)) return false;
            fputc(')', a->out);
        }
        fprintf(a->out, "}, %u)", op->as.call.args.count);
    }
    *type = aot_task_of(rt);
    return true;
}
