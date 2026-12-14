#include <stdio.h>
#include <string.h>

#include "aot.h"

/*
 * AOT function values.
 *
 * Every function value is the generated `AotFn` struct: a signature tag, an
 * erased code pointer and up to AOT_MAX_CAP captured values stored inline.
 * Lambda bodies take `AotFn *self` as their first C parameter. Calls go
 * through a per-signature `aot_inv<N>` helper that checks the tag at runtime
 * and then casts the erased pointer back to the concrete signature.
 */

static bool eq(const char *s, uint32_t len, const char *lit) {
    size_t n = strlen(lit);
    return len == n && memcmp(s, lit, n) == 0;
}

static bool scalar(const char *s, uint32_t len, bool allow_void,
                   AotType *out) {
    if (eq(s, len, "i8") || eq(s, len, "i16") || eq(s, len, "i32") ||
        eq(s, len, "i64") || eq(s, len, "u8") || eq(s, len, "u16") ||
        eq(s, len, "u32") || eq(s, len, "u64") || eq(s, len, "usize")) {
        *out = AOT_INT;
        return true;
    }
    if (eq(s, len, "f32") || eq(s, len, "f64")) { *out = AOT_FLOAT; return true; }
    if (eq(s, len, "bool")) { *out = AOT_BOOL; return true; }
    if (eq(s, len, "string")) { *out = AOT_STRING; return true; }
    if (allow_void && eq(s, len, "void")) { *out = AOT_VOID; return true; }
    return false;
}

bool aot_is_func(AotType t) {
    return (int)t >= AOT_FUNC_BASE && (int)t < AOT_THREAD_BASE;
}

AotSig *aot_sig(Aot *a, AotType t) {
    int i = (int)t - AOT_FUNC_BASE;
    return (i >= 0 && (uint32_t)i < a->nsigs) ? &a->sigs[i] : NULL;
}

AotType aot_func_ret(Aot *a, AotType t) {
    AotSig *s = aot_sig(a, t);
    return s ? s->ret : AOT_BAD;
}

static bool sig_type_ok(AotType t, bool allow_void) {
    if (t == AOT_INT || t == AOT_BOOL || t == AOT_FLOAT ||
        t == AOT_STRING || aot_is_func(t)) {
        return true;
    }
    return allow_void && t == AOT_VOID;
}

bool aot_sig_ok(AotType ret, const AotType *pt, uint32_t np) {
    if (!sig_type_ok(ret, true)) return false;
    for (uint32_t i = 0; i < np; i++) {
        if (!sig_type_ok(pt[i], false)) return false;
    }
    return true;
}

int aot_sig_add(Aot *a, AotType ret, const AotType *pt, uint32_t np) {
    for (uint32_t i = 0; i < a->nsigs; i++) {
        AotSig *s = &a->sigs[i];
        if (s->ret != ret || s->nparams != np) continue;
        uint32_t k = 0;
        while (k < np && s->pt[k] == pt[k]) k++;
        if (k == np) return (int)i;
    }
    if (a->nsigs == AOT_MAX_SIG || np > AOT_MAX_PARAM) return -1;
    AotSig *s = &a->sigs[a->nsigs];
    s->ret = ret;
    s->nparams = np;
    for (uint32_t i = 0; i < np; i++) s->pt[i] = pt[i];
    return (int)a->nsigs++;
}

/* Parses `Fn_<ret>_<param>...`. Returns false when the name is not a
 * reserved function type name; *out is AOT_BAD for a malformed signature. */
bool aot_fn_named_type(Aot *a, StrId name, AotType *out) {
    uint32_t len = 0;
    const char *s = ast_str(a->ast, name, &len);
    if (len < 2 || memcmp(s, "Fn", 2) != 0) return false;
    if (len == 2) { *out = AOT_BAD; return true; }
    if (s[2] != '_' || len >= 64) { *out = AOT_BAD; return true; }
    char buf[64];
    memcpy(buf, s + 3, len - 3);
    buf[len - 3] = '\0';
    AotType parts[AOT_MAX_PARAM + 1];
    uint32_t n = 0;
    char *p = buf;
    while (p && n < AOT_MAX_PARAM + 1) {
        parts[n] = AOT_BAD;
        char *u = strchr(p, '_');
        if (u) *u = '\0';
        uint32_t plen = (uint32_t)strlen(p);
        if (!scalar(p, plen, n == 0, &parts[n])) { *out = AOT_BAD; return true; }
        n++;
        p = u ? u + 1 : NULL;
    }
    if (p != NULL || n == 0 || !aot_sig_ok(parts[0], parts + 1, n - 1)) {
        *out = AOT_BAD;
        return true;
    }
    int si = aot_sig_add(a, parts[0], parts + 1, n - 1);
    *out = si < 0 ? AOT_BAD : (AotType)(AOT_FUNC_BASE + si);
    return true;
}

static bool wrap_add(Aot *a, uint32_t fi) {
    AstNode *f = &a->ast->nodes[a->funcs[fi]];
    AotType pt[AOT_MAX_PARAM];
    uint32_t np = f->as.func.params.count;
    if (np > AOT_MAX_PARAM) return true;
    for (uint32_t i = 0; i < np; i++) {
        NodeId pid = a->ast->extra[f->as.func.params.start + i];
        pt[i] = aot_type(a, a->ast->nodes[pid].as.param.type);
    }
    if (!aot_sig_ok(a->fret[fi], pt, np)) return true;
    int si = aot_sig_add(a, a->fret[fi], pt, np);
    if (si < 0 || a->nwraps == AOT_MAX_WRAP) return true;
    AotWrap *w = &a->wraps[a->nwraps];
    snprintf(w->cname, sizeof(w->cname), "wrp%u", a->nwraps);
    w->func = fi;
    w->type = (AotType)(AOT_FUNC_BASE + si);
    a->nwraps++;
    return true;
}

bool aot_collect_fn(Aot *a, NodeId program) {
    (void)program;
    for (uint32_t i = 0; i < a->nfuncs; i++) {
        if (!wrap_add(a, i)) {
            aot_error(a, a->ast->nodes[a->funcs[i]].span,
                      "too many function values for the AOT core");
            return false;
        }
    }
    for (NodeId i = 0; i < a->ast->node_count; i++) {
        AstNode *n = &a->ast->nodes[i];
        if (n->kind != N_TYPE_BASE) continue;
        AotType t = AOT_BAD;
        aot_fn_named_type(a, n->as.type.name, &t);
    }
    return aot_collect_lambdas(a);
}
bool aot_func_type_of(Aot *a, StrId name, AotType *type) {
    int fi = aot_find_func(a, name);
    *type = AOT_BAD;
    if (fi < 0) return false;
    for (uint32_t i = 0; i < a->nwraps; i++) {
        AotWrap *w = &a->wraps[i];
        if (w->func != (uint32_t)fi) continue;
        *type = w->type;
        return true;
    }
    return false;
}

bool aot_func_value(Aot *a, StrId name, AotType *type) {
    int fi = aot_find_func(a, name);
    *type = AOT_BAD;
    if (fi < 0) return false;
    if (!aot_func_type_of(a, name, type)) {
        aot_error(a, a->ast->nodes[a->funcs[fi]].span,
                  "function cannot be used as a value in the AOT core");
        return false;
    }
    for (uint32_t i = 0; i < a->nwraps; i++) {
        AotWrap *w = &a->wraps[i];
        if (w->func != (uint32_t)fi) continue;
        fprintf(a->out, "(AotFn){ .sig = %d, .fn = (AotFnPtr)%s }",
                (int)(w->type - AOT_FUNC_BASE), w->cname);
        return true;
    }
    return false;
}
