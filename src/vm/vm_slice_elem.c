#include <string.h>

#include "vm_internal.h"

Value vm_slice_read_elem(const uint8_t *p, uint8_t e) {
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
    case SLICE_BOOL: return value_bool(*p != 0);
    }
#undef GET
#undef GETU
    return value_nil();
}

bool vm_slice_write_elem(uint8_t *p, uint8_t e, Value v, const char **err) {
    if (e == SLICE_BOOL) {
        if (v.kind != V_BOOL && v.kind != V_INT) {
            *err = "slice write expects a bool";
            return false;
        }
        *p = (v.kind == V_BOOL ? v.as.b : v.as.i != 0) ? 1 : 0;
        return true;
    }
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

