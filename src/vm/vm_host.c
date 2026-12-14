#include <stdlib.h>
#include <string.h>

#include "vm_internal.h"

static GillsGrant *host_grant(VM *vm, uint32_t id, uint32_t gen) {
    Gills *g = &vm->gills;
    if (id >= g->gcount) {
        return NULL;
    }
    GillsGrant *gr = &g->grants[id];
    if (!gr->alive || gr->gen != gen) {
        return NULL;
    }
    return gr;
}

static bool to_public(VM *vm, Value v, BlowfishValue *out, void **lock) {
    memset(out, 0, sizeof(*out));
    *lock = NULL;
    switch (v.kind) {
    case V_NIL:
        out->kind = BLOW_VAL_NIL;
        return true;
    case V_BOOL:
        out->kind = BLOW_VAL_BOOL;
        out->as.b = v.as.b ? 1 : 0;
        return true;
    case V_INT:
        out->kind = BLOW_VAL_INT;
        out->as.i = v.as.i;
        return true;
    case V_FLOAT:
        out->kind = BLOW_VAL_FLOAT;
        out->as.f = v.as.f;
        return true;
    case V_STR: {
        char *p = (char *)malloc((size_t)v.as.str.len + 1);
        if (!p) return false;
        if (v.as.str.len) memcpy(p, v.as.str.s, v.as.str.len);
        p[v.as.str.len] = '\0';
        out->kind = BLOW_VAL_STRING;
        out->as.str.data = p;
        out->as.str.len = v.as.str.len;
        return true;
    }
    case V_PTR: {
        GillsGrant *gr = host_grant(vm, v.as.ptr.grant, v.as.ptr.gen);
        if (!gr || v.as.ptr.offset > gr->len) {
            return false;
        }
        out->kind = BLOW_VAL_SLICE;
        out->as.slice.data = gr->base + v.as.ptr.offset;
        out->as.slice.len = (uint32_t)(gr->len - v.as.ptr.offset);
        out->as.slice.perms = gr->perms;
#ifndef BLOW_PROFILE_MCU
        *lock = gr->shared_lock;
#endif
        return true;
    }
    case V_SLICE: {
        GillsGrant *gr = host_grant(vm, v.as.slice.grant, v.as.slice.gen);
        uint64_t bytes = (uint64_t)v.as.slice.len *
                         (gr && gr->agg_size ? gr->agg_size
                                             : slice_elem_width(v.as.slice.elem));
        if (!gr || v.as.slice.offset > gr->len ||
            bytes > gr->len - v.as.slice.offset || bytes > UINT32_MAX) {
            return false;
        }
        out->kind = BLOW_VAL_SLICE;
        out->as.slice.data = gr->base + v.as.slice.offset;
        out->as.slice.len = (uint32_t)bytes;
        out->as.slice.perms = gr->perms;
#ifndef BLOW_PROFILE_MCU
        *lock = gr->shared_lock;
#endif
        return true;
    }
    default:
        return false;
    }
}

static bool from_public(VM *vm, BlowfishValue *in, const BlowHostEntry *e,
                        Value *out, const char **err) {
    switch (in->kind) {
    case BLOW_VAL_NIL:
        *out = value_nil();
        return true;
    case BLOW_VAL_BOOL:
        *out = value_bool(in->as.b != 0);
        return true;
    case BLOW_VAL_INT:
        *out = value_int(in->as.i);
        return true;
    case BLOW_VAL_FLOAT:
        *out = value_float(in->as.f);
        return true;
    case BLOW_VAL_STRING: {
        uint32_t len = in->as.str.len;
        if (!in->as.str.data && len > 0) return false;
        char *p = (char *)vm_alloc(vm, (size_t)len + 1);
        if (!p) return false;
        if (len) memcpy(p, in->as.str.data, len);
        p[len] = '\0';
        *out = value_str(p, len);
        return true;
    }
    case BLOW_VAL_SLICE:
        if (e->ret_elem == 254) {
            return vm_result_slice_str(vm, in, out, err);
        }
        if (e->ret_elem == 255) {
            return vm_result_slice_agg(vm, in, e->ret_class,
                                       e->ret_class ? (uint32_t)strlen(e->ret_class) : 0,
                                       e->ret_size, out, err);
        }
        return vm_result_slice(vm, in, e->ret_elem, out, err);
    default:
        return false;
    }
}

static void free_owned(char **owned, uint32_t argc) {
    for (uint32_t i = 0; i < argc; i++) free(owned[i]);
}

bool vm_op_call_host(VM *vm, uint32_t name_id, uint32_t argc,
                     const char **err) {
    *err = NULL;
    uint32_t nlen = 0;
    const char *name = program_name(vm->prog, name_id, &nlen);
    const BlowHostEntry *entry = NULL;
    for (uint32_t i = 0; i < vm->host_count; i++) {
        const BlowHostEntry *e = &vm->hosts[i];
        if (strlen(e->name) == nlen && memcmp(e->name, name, nlen) == 0) {
            entry = e;
            break;
        }
    }
    if (!entry) {
        *err = "unlinked extern or unknown host function";
        return false;
    }
    if (entry->arity != argc) {
        *err = "host function arity mismatch";
        return false;
    }
    if (argc > 16) {
        *err = "too many host function arguments";
        return false;
    }

    uint32_t start = vm->sp - argc;
    BlowfishValue args[16];
    char *owned[16] = {0};
    void *locks[16] = {0};
    for (uint32_t i = 0; i < argc; i++) {
        if (!to_public(vm, vm->stack[start + i], &args[i], &locks[i])) {
            free_owned(owned, i);
            *err = "host functions accept primitives, strings and slices";
            return false;
        }
        if (args[i].kind == BLOW_VAL_STRING) {
            owned[i] = (char *)args[i].as.str.data;
        }
    }
    void *uniq[16];
    uint32_t nlock = 0;
    for (uint32_t i = 0; i < argc; i++) {
        if (!locks[i]) continue;
        bool seen = false;
        for (uint32_t k = 0; k < nlock; k++) {
            if (uniq[k] == locks[i]) { seen = true; break; }
        }
        if (!seen) uniq[nlock++] = locks[i];
    }
#ifndef BLOW_PROFILE_MCU
    for (uint32_t i = 0; i < nlock; i++) pthread_mutex_lock((pthread_mutex_t *)uniq[i]);
#endif
    BlowfishValue res = {BLOW_VAL_NIL, {0}};
    BlowfishStatus hs = entry->fn(args, argc, &res, entry->user);
#ifndef BLOW_PROFILE_MCU
    for (uint32_t i = 0; i < nlock; i++) pthread_mutex_unlock((pthread_mutex_t *)uniq[i]);
#else
    (void)uniq;
#endif
    if (hs != BLOW_OK) {
        free_owned(owned, argc);
        *err = "host function failed";
        return false;
    }
    Value out;
    if (!from_public(vm, &res, entry, &out, err)) {
        free_owned(owned, argc);
        if (!*err) *err = "host function returned an unsupported value";
        return false;
    }
    free_owned(owned, argc);
    vm->sp = start;
    vm_push(vm, out);
    return true;
}
