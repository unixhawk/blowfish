#include "neb.h"

#include <stdio.h>
#include <string.h>

#include "neb_internal.h"

static const char NEB_MAGIC[4] = {'B', 'L', 'O', 'W'};
#define NEB_VERSION 22u

static void set_err(char *err, size_t cap, const char *msg) {
    if (cap) {
        snprintf(err, cap, "%s", msg);
    }
}

static bool put_value(NebBuf *b, Value v) {
    neb_u8(b, (uint8_t)v.kind);
    switch (v.kind) {
    case V_NIL:
        break;
    case V_BOOL:
        neb_u8(b, v.as.b ? 1 : 0);
        break;
    case V_INT:
        neb_u64(b, (uint64_t)v.as.i);
        break;
    case V_FLOAT: {
        uint64_t bits = 0;
        memcpy(&bits, &v.as.f, sizeof(bits));
        neb_u64(b, bits);
        break;
    }
    case V_STR:
        neb_u32(b, v.as.str.len);
        neb_bytes(b, v.as.str.s, v.as.str.len);
        break;
    default:
        return false;
    }
    return b->ok;
}

static void put_chunks(NebBuf *b, const Program *p) {
    for (uint32_t i = 0; i < p->count; i++) {
        const Chunk *c = &p->chunks[i];
        neb_u32(b, c->count);
        neb_bytes(b, c->code, c->count);
        neb_u32(b, c->ccount);
        for (uint32_t k = 0; k < c->ccount; k++) {
            put_value(b, c->consts[k]);
        }
        neb_i32(b, c->arity);
        neb_i32(b, c->local_count);
    }
}

static void put_names(NebBuf *b, const Program *p) {
    for (uint32_t i = 0; i < p->name_count; i++) {
        neb_u32(b, p->names[i].len);
        neb_bytes(b, p->names[i].s, p->names[i].len);
    }
}

static bool build_body(const Program *p, NebBuf *body, char *err,
                       size_t errcap) {
    memset(body, 0, sizeof(*body));
    body->ok = true;

    neb_u32(body, p->main_chunk);
    neb_u32(body, p->global_count);
    neb_u32(body, p->count);
    neb_u32(body, p->name_count);
    neb_u32(body, p->method_count);
    neb_u32(body, p->field_count);

    put_chunks(body, p);
    put_names(body, p);
    for (uint32_t i = 0; i < p->method_count; i++) {
        neb_u32(body, p->methods[i].class_name);
        neb_u32(body, p->methods[i].method_name);
        neb_u32(body, p->methods[i].chunk);
        neb_i32(body, p->methods[i].arity);
    }
    for (uint32_t i = 0; i < p->field_count; i++) {
        neb_u32(body, p->fields[i].class_name);
        neb_u32(body, p->fields[i].field_name);
        neb_u32(body, p->fields[i].offset);
        neb_u32(body, p->fields[i].size);
        neb_u32(body, p->fields[i].class_size);
        neb_u32(body, p->fields[i].kind);
        neb_u32(body, p->fields[i].field_class);
    }

    if (!body->ok) {
        set_err(err, errcap, "out of memory while serializing");
        return false;
    }
    for (uint32_t i = 0; i < p->count; i++) {
        for (uint32_t k = 0; k < p->chunks[i].ccount; k++) {
            Value v = p->chunks[i].consts[k];
            if (v.kind != V_NIL && v.kind != V_BOOL && v.kind != V_INT &&
                v.kind != V_FLOAT && v.kind != V_STR) {
                set_err(err, errcap, "constant kind not serializable");
                return false;
            }
        }
    }
    return true;
}

bool neb_write(const Program *p, const char *path, char *err, size_t errcap) {
    NebBuf body;
    if (!build_body(p, &body, err, errcap)) {
        neb_buf_free(&body);
        return false;
    }

    NebBuf out;
    memset(&out, 0, sizeof(out));
    out.ok = true;
    neb_bytes(&out, NEB_MAGIC, 4);
    neb_u16(&out, (uint16_t)NEB_VERSION);
    neb_u16(&out, 0);
    neb_u32(&out, neb_hash(body.data, body.len));
    neb_bytes(&out, body.data, body.len);

    bool ok = out.ok && neb_save(path, &out);
    if (!ok) {
        set_err(err, errcap, "cannot write output file");
    }
    neb_buf_free(&body);
    neb_buf_free(&out);
    return ok;
}
