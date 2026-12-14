#include "neb.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "neb_internal.h"

#define NEB_MAX_ITEMS (1u << 24)

static void set_err(char *err, size_t cap, const char *msg) {
    if (cap) {
        snprintf(err, cap, "%s", msg);
    }
}

static bool read_value(Program *p, NebRd *r, Value *out, char *err,
                       size_t errcap) {
    uint8_t kind = neb_get_u8(r);
    switch (kind) {
    case V_NIL:
        *out = value_nil();
        break;
    case V_BOOL:
        *out = value_bool(neb_get_u8(r) != 0);
        break;
    case V_INT:
        *out = value_int((int64_t)neb_get_u64(r));
        break;
    case V_FLOAT: {
        uint64_t bits = neb_get_u64(r);
        double d = 0;
        memcpy(&d, &bits, sizeof(d));
        *out = value_float(d);
        break;
    }
    case V_STR: {
        uint32_t n = neb_get_u32(r);
        const uint8_t *s = neb_get_bytes(r, n);
        if (!s) {
            set_err(err, errcap, "truncated string constant");
            return false;
        }
        char *buf = program_alloc_string(p, n);
        memcpy(buf, s, n);
        *out = value_str(buf, n);
        break;
    }
    default:
        set_err(err, errcap, "unsupported constant kind");
        return false;
    }
    if (!r->ok) {
        set_err(err, errcap, "truncated constant");
        return false;
    }
    return true;
}

bool neb_read_chunks(Program *p, NebRd *r, uint32_t count, char *err,
                     size_t errcap) {
    for (uint32_t i = 0; i < count; i++) {
        if (program_new_chunk(p) != i) {
            set_err(err, errcap, "chunk table mismatch");
            return false;
        }
        Chunk *c = program_chunk(p, i);

        uint32_t n = neb_get_u32(r);
        if (!r->ok || (size_t)n > r->len) {
            set_err(err, errcap, "bad chunk code size");
            return false;
        }
        const uint8_t *code = neb_get_bytes(r, n);
        if (!code) {
            set_err(err, errcap, "truncated chunk code");
            return false;
        }
        c->code = (uint8_t *)malloc(n ? n : 1);
        if (!c->code) {
            set_err(err, errcap, "out of memory");
            return false;
        }
        memcpy(c->code, code, n);
        c->count = n;
        c->cap = n;

        uint32_t cc = neb_get_u32(r);
        if (!r->ok || cc > NEB_MAX_ITEMS ||
            (size_t)cc > r->len - r->pos) {
            set_err(err, errcap, "bad constant count");
            return false;
        }
        if (cc) {
            c->consts = (Value *)calloc(cc, sizeof(Value));
            if (!c->consts) {
                set_err(err, errcap, "out of memory");
                return false;
            }
            c->ccount = cc;
            c->ccap = cc;
        }
        for (uint32_t k = 0; k < cc; k++) {
            if (!read_value(p, r, &c->consts[k], err, errcap)) {
                return false;
            }
        }
        c->arity = neb_get_i32(r);
        c->local_count = neb_get_i32(r);
        if (!r->ok) {
            set_err(err, errcap, "truncated chunk header");
            return false;
        }
    }
    return true;
}

bool neb_read_names(Program *p, NebRd *r, uint32_t count, char *err,
                    size_t errcap) {
    if (!count) {
        return true;
    }
    p->names = (BlowName *)calloc(count, sizeof(BlowName));
    if (!p->names) {
        set_err(err, errcap, "out of memory");
        return false;
    }
    p->name_count = count;
    p->name_cap = count;
    for (uint32_t i = 0; i < count; i++) {
        uint32_t n = neb_get_u32(r);
        const uint8_t *s = neb_get_bytes(r, n);
        if (!s) {
            set_err(err, errcap, "truncated name");
            return false;
        }
        char *buf = program_alloc_string(p, n);
        memcpy(buf, s, n);
        p->names[i].s = buf;
        p->names[i].len = n;
    }
    return true;
}

bool neb_read_methods(Program *p, NebRd *r, uint32_t count, char *err,
                      size_t errcap) {
    if (!count) {
        return true;
    }
    p->methods = (MethodDesc *)calloc(count, sizeof(MethodDesc));
    if (!p->methods) {
        set_err(err, errcap, "out of memory");
        return false;
    }
    p->method_count = count;
    p->method_cap = count;
    for (uint32_t i = 0; i < count; i++) {
        p->methods[i].class_name = neb_get_u32(r);
        p->methods[i].method_name = neb_get_u32(r);
        p->methods[i].chunk = neb_get_u32(r);
        p->methods[i].arity = neb_get_i32(r);
    }
    if (!r->ok) {
        set_err(err, errcap, "truncated method table");
        return false;
    }
    return true;
}

bool neb_read_fields(Program *p, NebRd *r, uint32_t count, char *err,
                     size_t errcap) {
    if (!count) {
        return true;
    }
    p->fields = (FieldDesc *)calloc(count, sizeof(FieldDesc));
    if (!p->fields) {
        set_err(err, errcap, "out of memory");
        return false;
    }
    p->field_count = count;
    p->field_cap = count;
    for (uint32_t i = 0; i < count; i++) {
        p->fields[i].class_name = neb_get_u32(r);
        p->fields[i].field_name = neb_get_u32(r);
        p->fields[i].offset = neb_get_u32(r);
        p->fields[i].size = neb_get_u32(r);
        p->fields[i].class_size = neb_get_u32(r);
        p->fields[i].kind = neb_get_u32(r);
        p->fields[i].field_class = neb_get_u32(r);
    }
    if (!r->ok) {
        set_err(err, errcap, "truncated field table");
        return false;
    }
    return true;
}
