#include <string.h>

#include "blow.h"
#include "vm_internal.h"

#define PERM_READ 1u
#define PERM_WRITE 2u
#define MAX_RESULT_SLICE BLOW_MAX_RESULT_SLICE

/* A native result is copied into the VM heap and exposed as a reserved
 * read-only grant; the foreign pointer is never stored. */
static const char host_result_grant[] = "<native result>";

bool vm_result_slice(VM *vm, BlowfishValue *in, uint8_t elem, Value *out,
                     const char **err) {
    uint32_t len = in->as.slice.len;
    uint32_t width = slice_elem_width(elem);
    bool null_len = !in->as.slice.data && len > 0;
    bool too_big = len > MAX_RESULT_SLICE;
    bool no_read = !(in->as.slice.perms & BLOW_PERM_READ);
    bool bad_len = len % width != 0;
    if (null_len || too_big || no_read || bad_len) {
        *err = null_len ? "host returned a null slice pointer with a length"
             : too_big   ? "host returned an oversized slice"
             : no_read   ? "host returned a slice that is not readable"
                         : "host returned a slice with a partial element";
        return false;
    }
    uint8_t *copy = (uint8_t *)vm_alloc(vm, (size_t)len + 1);
    if (len) memcpy(copy, in->as.slice.data, len);
    copy[len] = '\0';
    uint32_t id = gills_grant(&vm->gills, host_result_grant,
                              (uint32_t)(sizeof(host_result_grant) - 1), copy,
                              (size_t)len, BLOW_PERM_READ);
    vm->gills.grants[id].reserved = true;
    *out = value_slice(id, 0, len / width, vm->gills.grants[id].gen, elem);
    return true;
}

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
    uint64_t span = (uint64_t)s.as.slice.len *
                    (gr->agg_size ? gr->agg_size
                                  : slice_elem_width(s.as.slice.elem));
    if ((uint64_t)s.as.slice.offset + span > gr->len) {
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
    uint32_t width = slice_elem_width(obj.as.slice.elem);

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
        *result = value_ptr(obj.as.slice.grant, offset, obj.as.slice.gen,
                            obj.as.slice.elem);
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
#ifndef BLOW_PROFILE_MCU
        if (gr->shared_lock) pthread_mutex_lock(gr->shared_lock);
#endif
        if (gr->str_slice) {
            bool ok = vm_slice_read_str(vm, gr, (uint32_t)arg.as.i, result, err);
#ifndef BLOW_PROFILE_MCU
            if (gr->shared_lock) pthread_mutex_unlock(gr->shared_lock);
#endif
            return ok;
        }
        if (gr->agg_size) {
            bool ok = vm_slice_read_agg(vm, gr, (uint32_t)arg.as.i, result,
                                        err);
#ifndef BLOW_PROFILE_MCU
            if (gr->shared_lock) pthread_mutex_unlock(gr->shared_lock);
#endif
            return ok;
        }
        *result = vm_slice_read_elem(gr->base + offset + (uint32_t)arg.as.i * width,
                            obj.as.slice.elem);
#ifndef BLOW_PROFILE_MCU
        if (gr->shared_lock) pthread_mutex_unlock(gr->shared_lock);
#endif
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
#ifndef BLOW_PROFILE_MCU
        if (gr->shared_lock) pthread_mutex_lock(gr->shared_lock);
#endif
        bool ok = gr->str_slice
                      ? vm_slice_write_str(vm, gr, (uint32_t)arg.as.i, arg2,
                                           err)
                  : gr->agg_size
                      ? vm_slice_write_agg(vm, gr, (uint32_t)arg.as.i, arg2,
                                           err)
                      : vm_slice_write_elem(
                            gr->base + offset + (uint32_t)arg.as.i * width,
                            obj.as.slice.elem, arg2, err);
#ifndef BLOW_PROFILE_MCU
        if (gr->shared_lock) pthread_mutex_unlock(gr->shared_lock);
#endif
        if (!ok) return false;
        *result = value_bool(true);
        return true;
    default:
        *handled = false;
        return true;
    }
}
