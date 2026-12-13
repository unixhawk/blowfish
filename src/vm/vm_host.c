#include <string.h>

#include "vm_internal.h"

static bool to_public(Value v, BlowfishValue *out) {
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
    default:
        return false;
    }
}

static bool from_public(BlowfishValue *in, Value *out) {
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
    default:
        return false;
    }
}

bool vm_op_call_host(VM *vm, uint32_t name_id, uint32_t argc,
                     const char **err) {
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
    for (uint32_t i = 0; i < argc; i++) {
        if (!to_public(vm->stack[start + i], &args[i])) {
            *err = "host functions accept primitive arguments only";
            return false;
        }
    }
    BlowfishValue res;
    res.kind = BLOW_VAL_NIL;
    res.as.i = 0;
    if (entry->fn(args, argc, &res, entry->user) != BLOW_OK) {
        *err = "host function failed";
        return false;
    }
    Value out;
    if (!from_public(&res, &out)) {
        *err = "host function returned an unsupported value";
        return false;
    }
    vm->sp = start;
    vm_push(vm, out);
    return true;
}
