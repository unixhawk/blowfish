#include "vm_internal.h"

#define PERM_READ 1u
#define PERM_WRITE 2u

static GillsGrant *slice_grant(VM *vm, Value s, const char **err) {
    Gills *g = &vm->gills;
    if (s.as.slice.grant >= g->gcount) {
        *err = "slice has an invalid grant";
        return NULL;
    }
    GillsGrant *gr = &g->grants[s.as.slice.grant];
    if (!gr->alive || gr->gen != s.as.slice.gen) {
        *err = "slice refers to a revoked grant";
        return NULL;
    }
    if ((uint64_t)s.as.slice.offset + s.as.slice.len > gr->len) {
        *err = "slice is outside the granted region";
        return NULL;
    }
    return gr;
}

bool vm_slice_method(VM *vm, MethodId m, Value obj, uint32_t argc,
                     Value arg, Value arg2, Value *result, bool *handled,
                     const char **err) {
    *handled = true;
    GillsGrant *gr = slice_grant(vm, obj, err);
    if (!gr) {
        return false;
    }
    uint32_t offset = obj.as.slice.offset;
    uint32_t len = obj.as.slice.len;

    switch (m) {
    case M_LEN:
        if (argc != 0) {
            *err = "len expects no arguments";
            return false;
        }
        *result = value_int(len);
        return true;
    case M_PTR:
        if (argc != 0) {
            *err = "ptr expects no arguments";
            return false;
        }
        *result = value_ptr(obj.as.slice.grant, offset, obj.as.slice.gen);
        return true;
    case M_READ:
        if (argc != 1) {
            *err = "read expects one index";
            return false;
        }
        if (!(gr->perms & PERM_READ)) {
            *err = "grant is not readable";
            return false;
        }
        if (arg.kind != V_INT || arg.as.i < 0 || (uint64_t)arg.as.i >= len) {
            *err = "slice index out of bounds";
            return false;
        }
        *result = value_int(gr->base[offset + (uint32_t)arg.as.i]);
        return true;
    case M_WRITE:
        if (argc != 2) {
            *err = "write expects an index and a byte";
            return false;
        }
        if (!(gr->perms & PERM_WRITE)) {
            *err = "grant is not writable";
            return false;
        }
        if (arg.kind != V_INT || arg.as.i < 0 || (uint64_t)arg.as.i >= len) {
            *err = "slice index out of bounds";
            return false;
        }
        if (arg2.kind != V_INT || arg2.as.i < 0 || arg2.as.i > 255) {
            *err = "write expects a byte value";
            return false;
        }
        gr->base[offset + (uint32_t)arg.as.i] = (uint8_t)arg2.as.i;
        *result = value_bool(true);
        return true;
    default:
        *handled = false;
        return true;
    }
}
