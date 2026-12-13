#include <stdlib.h>
#include <string.h>

#include "vm_internal.h"

/* A slice result is copied into the VM heap during the call and exposed as a
 * reserved read-only grant. The GC marks the grant base for live slices, so
 * the copy is collected with the slice. The name is not user-resolvable. */
static const char host_result_grant[] = "<native result>";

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

static bool to_public(VM *vm, Value v, BlowfishValue *out) {
    memset(out, 0, sizeof(*out));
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
        return true;
    }
    case V_SLICE: {
        GillsGrant *gr = host_grant(vm, v.as.slice.grant, v.as.slice.gen);
        if (!gr || v.as.slice.offset > gr->len ||
            v.as.slice.len > gr->len - v.as.slice.offset) {
            return false;
        }
        out->kind = BLOW_VAL_SLICE;
        out->as.slice.data = gr->base + v.as.slice.offset;
        out->as.slice.len = v.as.slice.len;
        out->as.slice.perms = gr->perms;
        return true;
    }
    default:
        return false;
    }
}

/* Copies a host slice result into VM-owned storage and registers it as a
 * read-only grant. `perms` is informational: only read is required, and the
 * copy is read-only because writes could not reach the native buffer. */
static bool result_slice(VM *vm, BlowfishValue *in, Value *out,
                         const char **err) {
    uint32_t len = in->as.slice.len;
    bool null_len = !in->as.slice.data && len > 0;
    bool too_big = len > BLOW_MAX_RESULT_SLICE;
    bool no_read = !(in->as.slice.perms & BLOW_PERM_READ);
    if (null_len || too_big || no_read) {
        *err = null_len ? "host returned a null slice pointer with a length"
             : too_big   ? "host returned an oversized slice"
                         : "host returned a slice that is not readable";
        return false;
    }
    uint8_t *copy = (uint8_t *)vm_alloc(vm, (size_t)len + 1);
    if (len) memcpy(copy, in->as.slice.data, len);
    copy[len] = '\0';
    uint32_t id = gills_grant(&vm->gills, host_result_grant,
                              (uint32_t)(sizeof(host_result_grant) - 1), copy,
                              (size_t)len, BLOW_PERM_READ);
    vm->gills.grants[id].reserved = true;
    *out = value_slice(id, 0, len, vm->gills.grants[id].gen);
    return true;
}

static bool from_public(VM *vm, BlowfishValue *in, Value *out,
                        const char **err) {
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
        return result_slice(vm, in, out, err);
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
    for (uint32_t i = 0; i < argc; i++) {
        if (!to_public(vm, vm->stack[start + i], &args[i])) {
            free_owned(owned, i);
            *err = "host functions accept primitives, strings and slices";
            return false;
        }
        if (args[i].kind == BLOW_VAL_STRING) {
            owned[i] = (char *)args[i].as.str.data;
        }
    }
    BlowfishValue res = {BLOW_VAL_NIL, {0}};
    if (entry->fn(args, argc, &res, entry->user) != BLOW_OK) {
        free_owned(owned, argc);
        *err = "host function failed";
        return false;
    }
    Value out;
    if (!from_public(vm, &res, &out, err)) {
        free_owned(owned, argc);
        if (!*err) *err = "host function returned an unsupported value";
        return false;
    }
    free_owned(owned, argc);
    vm->sp = start;
    vm_push(vm, out);
    return true;
}
