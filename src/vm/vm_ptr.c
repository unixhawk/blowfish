#include "vm_internal.h"
#include "slice_elem.h"

#define PERM_READ 1u
#define PERM_WRITE 2u

static GillsGrant *grant_for(VM *vm, uint32_t id, uint32_t gen,
                             const char **err) {
    Gills *g = &vm->gills;
    if (id >= g->gcount) {
        *err = "pointer has an invalid grant";
        return NULL;
    }
    GillsGrant *gr = &g->grants[id];
    if (!gr->alive || gr->gen != gen) {
        *err = "pointer refers to a revoked grant";
        return NULL;
    }
    return gr;
}

static GillsGrant *grant_at(VM *vm, Value p, const char **err) {
    GillsGrant *gr =
        grant_for(vm, p.as.ptr.grant, p.as.ptr.gen, err);
    if (!gr) {
        return NULL;
    }
    return gr;
}

bool vm_ptr_arith(VM *vm, Value p, int64_t delta, Value *out,
                  const char **err) {
    GillsGrant *gr = grant_for(vm, p.as.ptr.grant, p.as.ptr.gen, err);
    if (!gr) {
        return false;
    }
    int64_t scaled;
    uint32_t width = slice_elem_width(p.as.ptr.elem);
    if (__builtin_mul_overflow(delta, (int64_t)width, &scaled)) {
        *err = "pointer arithmetic overflow";
        return false;
    }
    int64_t off;
    if (__builtin_add_overflow((int64_t)p.as.ptr.offset, scaled, &off)) {
        *err = "pointer arithmetic overflow";
        return false;
    }
    if (off < 0 || (uint64_t)off > gr->len) {
        *err = "pointer is outside the granted region";
        return false;
    }
    *out = value_ptr(p.as.ptr.grant, (uint32_t)off, p.as.ptr.gen,
                     p.as.ptr.elem);
    return true;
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
    vm_push(vm, value_ptr((uint32_t)id, 0, gr->gen, SLICE_U8));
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
        uint32_t rw = slice_elem_width(obj.as.ptr.elem);
        if ((uint64_t)obj.as.ptr.offset + rw > gr->len) {
            *err = "pointer is outside the granted region";
            return false;
        }
#ifndef BLOW_PROFILE_MCU
        if (gr->shared_lock) pthread_mutex_lock(gr->shared_lock);
#endif
        *result = vm_slice_read_elem(gr->base + obj.as.ptr.offset,
                                     obj.as.ptr.elem);
#ifndef BLOW_PROFILE_MCU
        if (gr->shared_lock) pthread_mutex_unlock(gr->shared_lock);
#endif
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
        uint32_t ww = slice_elem_width(obj.as.ptr.elem);
        if ((uint64_t)obj.as.ptr.offset + ww > gr->len) {
            *err = "pointer is outside the granted region";
            return false;
        }
#ifndef BLOW_PROFILE_MCU
        if (gr->shared_lock) pthread_mutex_lock(gr->shared_lock);
#endif
        bool ok = vm_slice_write_elem(gr->base + obj.as.ptr.offset,
                                      obj.as.ptr.elem, arg, err);
#ifndef BLOW_PROFILE_MCU
        if (gr->shared_lock) pthread_mutex_unlock(gr->shared_lock);
#endif
        if (!ok) return false;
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
        return vm_ptr_arith(vm, obj, arg.as.i, result, err);
    }
    case M_SLICE: {
        if (argc != 1) {
            *err = "slice expects one argument";
            return false;
        }
        if (arg.kind != V_INT || arg.as.i < 0) {
            *err = "slice expects a non-negative length";
            return false;
        }
        uint64_t span = (uint64_t)arg.as.i *
                        slice_elem_width(obj.as.ptr.elem);
        uint64_t end = (uint64_t)obj.as.ptr.offset + span;
        if (end > gr->len) {
            *err = "slice exceeds the granted region";
            return false;
        }
        *result = value_slice(obj.as.ptr.grant, obj.as.ptr.offset,
                              (uint32_t)arg.as.i, obj.as.ptr.gen,
                              obj.as.ptr.elem);
        return true;
    }
    default:
        *handled = false;
        return true;
    }
}

bool vm_op_ptr_cast(VM *vm, uint8_t elem, const char **err) {
    Value v = vm_pop(vm);
    if (v.kind == V_PTR) {
        vm_push(vm, value_ptr(v.as.ptr.grant, v.as.ptr.offset, v.as.ptr.gen,
                              elem));
        return true;
    }
    if (v.kind == V_SLICE) {
        vm_push(vm, value_slice(v.as.slice.grant, v.as.slice.offset,
                                v.as.slice.len, v.as.slice.gen, elem));
        return true;
    }
    *err = "pointer cast requires a pointer or slice";
    return false;
}
