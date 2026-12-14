#include <stdio.h>

#include "aot.h"

static void inv_args(Aot *a, AotSig *s, bool names) {
    for (uint32_t i = 0; i < s->nparams; i++) {
        if (names) fprintf(a->out, ", %s a%u", aot_ctype(a, s->pt[i]), i);
        else fprintf(a->out, ", %s", aot_ctype(a, s->pt[i]));
    }
}

static void inv_call_args(Aot *a, AotSig *s) {
    for (uint32_t i = 0; i < s->nparams; i++) {
        fprintf(a->out, ", a%u", i);
    }
}

static void inv_ret(Aot *a, AotType ret) {
    if (ret == AOT_VOID) fputs("void", a->out);
    else fputs(aot_ctype(a, ret), a->out);
}

static void inv_default(Aot *a, AotType ret) {
    if (ret == AOT_VOID) fputs("        return;\n", a->out);
    else if (ret == AOT_STRING) fputs("        return NULL;\n", a->out);
    else if (ret == AOT_FLOAT) fputs("        return 0.0;\n", a->out);
    else if (ret == AOT_BOOL) fputs("        return false;\n", a->out);
    else if (aot_is_func(ret)) fputs("        return (AotFn){0};\n", a->out);
    else fputs("        return 0;\n", a->out);
}

void aot_emit_fn_support(Aot *a) {
    fprintf(a->out,
            "typedef void (*AotFnPtr)(void);\n"
            "typedef struct AotFn {\n"
            "    int64_t sig;\n    AotFnPtr fn;\n"
            "    int64_t ci[%d];\n    double cf[%d];\n"
            "    const char *cs[%d];\n    void *cp[%d];\n"
            "    struct AotFn *af[%d];\n"
            "} AotFn;\n"
            "static void *aot_fn_box(const void *p, size_t n) {\n"
            "    void *q = aot_alloc(n);\n"
            "    memcpy(q, p, n);\n"
            "    return q;\n"
            "}\n\n",
            AOT_MAX_CAP, AOT_MAX_CAP, AOT_MAX_CAP, AOT_MAX_CAP,
            AOT_MAX_CAP);
    for (uint32_t i = 0; i < a->nsigs; i++) {
        AotSig *s = &a->sigs[i];
        fputs("static ", a->out);
        inv_ret(a, s->ret);
        fprintf(a->out, " aot_inv%u(AotFn self", i);
        inv_args(a, s, true);
        fprintf(a->out, ") {\n    if (!self.fn || self.sig != %u) {\n"
                        "        aot_throw(\"AOT function signature mismatch\");\n", i);
        inv_default(a, s->ret);
        fputs("    }\n    ", a->out);
        if (s->ret != AOT_VOID) fputs("return ", a->out);
        fputs("((", a->out);
        inv_ret(a, s->ret);
        fputs(" (*)(AotFn *", a->out);
        inv_args(a, s, false);
        fputs("))self.fn)(&self", a->out);
        inv_call_args(a, s);
        fputs(");\n}\n\n", a->out);
    }
}

void aot_emit_fn_protos(Aot *a) {
    for (uint32_t i = 0; i < a->nlambdas; i++) {
        AotLambda *l = &a->lambdas[i];
        AotSig *s = &a->sigs[l->sig];
        fputs("static ", a->out);
        inv_ret(a, s->ret);
        fprintf(a->out, " %s(AotFn *self", l->cname);
        inv_args(a, s, true);
        fputs(");\n", a->out);
    }
    for (uint32_t i = 0; i < a->nwraps; i++) {
        AotWrap *w = &a->wraps[i];
        AotSig *s = aot_sig(a, w->type);
        fputs("static ", a->out);
        inv_ret(a, s->ret);
        fprintf(a->out, " %s(AotFn *self", w->cname);
        inv_args(a, s, true);
        fputs(");\n", a->out);
    }
}

void aot_emit_fn_wraps(Aot *a) {
    for (uint32_t i = 0; i < a->nwraps; i++) {
        AotWrap *w = &a->wraps[i];
        AotSig *s = aot_sig(a, w->type);
        fputs("static ", a->out);
        inv_ret(a, s->ret);
        fprintf(a->out, " %s(AotFn *self", w->cname);
        inv_args(a, s, true);
        fputs(") {\n    (void)self;\n    ", a->out);
        if (s->ret != AOT_VOID) fputs("return ", a->out);
        fprintf(a->out, "%s(", a->fname[w->func]);
        for (uint32_t k = 0; k < s->nparams; k++) {
            fprintf(a->out, "%sa%u", k ? ", " : "", k);
        }
        fputs(");\n}\n\n", a->out);
    }
}
