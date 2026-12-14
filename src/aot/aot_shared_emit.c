#include <stdio.h>
#include <string.h>

#include "aot.h"

static bool emit_supported(AotType t) {
    return t == AOT_INT || t == AOT_BOOL || t == AOT_FLOAT ||
           t == AOT_STRING;
}

static const char *emit_box(AotType t) {
    if (t == AOT_BOOL) return "aot_box_bool";
    if (t == AOT_FLOAT) return "aot_box_f64";
    if (t == AOT_STRING) return "aot_box_str";
    return "aot_box_i64";
}

static const char *emit_unbox(AotType t) {
    if (t == AOT_BOOL) return "aot_unbox_bool";
    if (t == AOT_FLOAT) return "aot_unbox_f64";
    if (t == AOT_STRING) return "aot_unbox_str";
    return "aot_unbox_i64";
}

void aot_emit_shared_support(Aot *a) {
    fputs(
        "typedef struct AotShared { pthread_mutex_t mu; AotDyn v; } AotShared;\n"
        "static AotShared *aot_shared_new(AotDyn v) {\n"
        "    AotShared *s = (AotShared *)aot_alloc(sizeof *s); memset(s, 0, sizeof *s);\n"
        "    pthread_mutex_init(&s->mu, NULL); s->v = v; return s;\n"
        "}\n"
        "static AotDyn aot_shared_get(AotShared *s) {\n"
        "    pthread_mutex_lock(&s->mu); AotDyn v = s->v;\n"
        "    pthread_mutex_unlock(&s->mu); return v;\n"
        "}\n"
        "static void aot_shared_set(AotShared *s, AotDyn v) {\n"
        "    pthread_mutex_lock(&s->mu); s->v = v; pthread_mutex_unlock(&s->mu);\n"
        "}\n"
        "static AotDyn aot_dyn_add(AotDyn a, AotDyn b) {\n"
        "    if (a.tag == 1 && b.tag == 1) return aot_box_i64(a.i + b.i);\n"
        "    if (a.tag == 3 && b.tag == 3) return aot_box_f64(a.f + b.f);\n"
        "    aot_throw(\"Shared.add type mismatch\"); AotDyn z; memset(&z,0,sizeof z); return z;\n"
        "}\n"
        "static void aot_shared_add(AotShared *s, AotDyn v) {\n"
        "    pthread_mutex_lock(&s->mu); s->v = aot_dyn_add(s->v, v);\n"
        "    pthread_mutex_unlock(&s->mu);\n"
        "}\n\n", a->out);
    for (uint32_t si = 0; si < a->nsigs; si++) {
        AotSig *sig = &a->sigs[si];
        if (sig->nparams != 1 || sig->ret != sig->pt[0] || !emit_supported(sig->ret))
            continue;
        const char *ct = aot_ctype(a, sig->ret);
        fprintf(a->out,
                "static %s aot_shared_lock_sig%u(AotShared *s, AotFn fn) {\n"
                "    pthread_mutex_lock(&s->mu); AotDyn cur = s->v;\n"
                "    AotTryFrame f; f.prev = aot_try_top; aot_try_top = &f;\n"
                "    if (setjmp(f.env) == 0) {\n"
                "        %s arg = %s(cur); %s r = aot_inv%u(fn, arg);\n"
                "        s->v = %s(r); aot_try_top = f.prev;\n"
                "        pthread_mutex_unlock(&s->mu); return r;\n"
                "    }\n"
                "    aot_try_top = f.prev; pthread_mutex_unlock(&s->mu);\n"
                "    aot_throw(aot_error_value);\n"
                "    %s z; memset(&z, 0, sizeof z); return z;\n"
                "}\n\n",
                ct, si, ct, emit_unbox(sig->pt[0]), ct, si,
                emit_box(sig->ret), ct);
    }
}
