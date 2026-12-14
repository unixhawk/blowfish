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
                    slice_elem_width(s.as.slice.elem);
    if ((uint64_t)s.as.slice.offset + span > gr->len) {
        *err = "slice is outside the granted region";
        return NULL;
    }
    return gr;
}

static Value read_elem(const uint8_t *p, uint8_t e) {
#define GET(T, E) \
    case E: { T t; memcpy(&t, p, sizeof t); return value_int((int64_t)t); }
#define GETU(T, E) \
    case E: { T t; memcpy(&t, p, sizeof t); return value_int((int64_t)t); }
    switch (e) {
    GETU(uint8_t, SLICE_U8)
    GET(int8_t, SLICE_I8)
    GETU(uint16_t, SLICE_U16)
    GET(int16_t, SLICE_I16)
    GETU(uint32_t, SLICE_U32)
    GET(int32_t, SLICE_I32)
    GETU(uint64_t, SLICE_U64)
    GET(int64_t, SLICE_I64)
    GETU(uint64_t, SLICE_USIZE)
    case SLICE_F32: { float f; memcpy(&f, p, 4); return value_float(f); }
    case SLICE_F64: { double d; memcpy(&d, p, 8); return value_float(d); }
    }
#undef GET
#undef GETU
    return value_nil();
}

static bool write_elem(uint8_t *p, uint8_t e, Value v, const char **err) {
    if (slice_elem_is_float(e)) {
        double d;
        if (v.kind == V_FLOAT) d = v.as.f;
        else if (v.kind == V_INT) d = (double)v.as.i;
        else { *err = "slice write expects a number"; return false; }
        if (e == SLICE_F32) { float f = (float)d; memcpy(p, &f, 4); }
        else memcpy(p, &d, 8);
        return true;
    }
    if (v.kind != V_INT) { *err = "slice write expects a number"; return false; }
    int64_t x = v.as.i;
#define PUTU(T, E) \
    case E: { if (x < 0 || (uint64_t)x > (uint64_t)(T)-1) break; \
              T t = (T)x; memcpy(p, &t, sizeof t); return true; }
#define PUTS(T, E) \
    case E: { T t = (T)x; if ((int64_t)t != x) break; \
              memcpy(p, &t, sizeof t); return true; }
    switch (e) {
    PUTU(uint8_t, SLICE_U8)
    PUTS(int8_t, SLICE_I8)
    PUTU(uint16_t, SLICE_U16)
    PUTS(int16_t, SLICE_I16)
    PUTU(uint32_t, SLICE_U32)
    PUTS(int32_t, SLICE_I32)
    PUTU(uint64_t, SLICE_U64)
    PUTS(int64_t, SLICE_I64)
    PUTU(uint64_t, SLICE_USIZE)
    default: break;
    }
#undef PUTU
#undef PUTS
    *err = "slice write value out of range";
    return false;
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
        *result = read_elem(gr->base + offset + (uint32_t)arg.as.i * width,
                            obj.as.slice.elem);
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
        if (!write_elem(gr->base + offset + (uint32_t)arg.as.i * width,
                        obj.as.slice.elem, arg2, err)) {
            return false;
        }
        *result = value_bool(true);
        return true;
    default:
        *handled = false;
        return true;
    }
}
