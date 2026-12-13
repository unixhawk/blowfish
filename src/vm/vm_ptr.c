#include "vm_internal.h"

#define PERM_READ 1u
#define PERM_WRITE 2u

static GillsGrant *grant_at(VM *vm, Value p, const char **err) {
    Gills *g = &vm->gills;
    if (p.as.ptr.grant >= g->gcount) {
        *err = "pointer has an invalid grant";
        return NULL;
    }
    GillsGrant *gr = &g->grants[p.as.ptr.grant];
    if (!gr->alive || gr->gen != p.as.ptr.gen) {
        *err = "pointer refers to a revoked grant";
        return NULL;
    }
    if (p.as.ptr.offset >= gr->len) {
        *err = "pointer is outside the granted region";
        return NULL;
    }
    return gr;
}

bool vm_op_grant(VM *vm, const char **err) {
    Value name = vm_pop(vm);
    if (name.kind != V_STR) {
        *err = "grant requires a string name";
        return false;
    }
    int id = gills_find_grant(&vm->gills, name.as.str.s, name.as.str.len);
    if (id < 0) {
        *err = "unknown grant";
        return false;
    }
    GillsGrant *gr = &vm->gills.grants[id];
    vm_push(vm, value_ptr((uint32_t)id, 0, gr->gen));
    return true;
}

bool vm_ptr_method(VM *vm, MethodId m, Value obj, uint32_t argc, Value arg,
                   Value *result, bool *handled, const char **err) {
    *handled = true;
    GillsGrant *gr = grant_at(vm, obj, err);
    if (!gr) {
        return false;
    }
    switch (m) {
    case M_READ:
        if (argc != 0) {
            *err = "read expects no arguments";
            return false;
        }
        if (!(gr->perms & PERM_READ)) {
            *err = "grant is not readable";
            return false;
        }
        *result = value_int(gr->base[obj.as.ptr.offset]);
        return true;
    case M_WRITE:
        if (argc != 1) {
            *err = "write expects one argument";
            return false;
        }
        if (!(gr->perms & PERM_WRITE)) {
            *err = "grant is not writable";
            return false;
        }
        if (arg.kind != V_INT || arg.as.i < 0 || arg.as.i > 255) {
            *err = "write expects a byte value";
            return false;
        }
        gr->base[obj.as.ptr.offset] = (uint8_t)arg.as.i;
        *result = value_bool(true);
        return true;
    case M_OFFSET: {
        if (argc != 1) {
            *err = "offset expects one argument";
            return false;
        }
        if (arg.kind != V_INT || arg.as.i < 0) {
            *err = "offset expects a non-negative integer";
            return false;
        }
        uint64_t off = (uint64_t)obj.as.ptr.offset + (uint64_t)arg.as.i;
        if (off > gr->len) {
            *err = "pointer is outside the granted region";
            return false;
        }
        *result = value_ptr(obj.as.ptr.grant, (uint32_t)off, obj.as.ptr.gen);
        return true;
    }
    default:
        *handled = false;
        return true;
    }
}
