#include "neb.h"

#include <stdio.h>
#include <string.h>

#include "neb_internal.h"
#include "neb_validate.h"

#define NEB_VERSION 15u
#define NEB_MAX_ITEMS (1u << 24)
#define NEB_MAX_GLOBALS (1u << 20)

static void set_err(char *err, size_t cap, const char *msg) {
    if (cap) {
        snprintf(err, cap, "%s", msg);
    }
}

static bool parse(Program *p, NebBuf *file, char *err, size_t errcap) {
    NebRd r = {file->data, file->len, 0, true};
    const uint8_t *magic = neb_get_bytes(&r, 4);
    if (!magic || memcmp(magic, "BLOW", 4) != 0) {
        set_err(err, errcap, "not a .neb file");
        return false;
    }
    uint16_t version = neb_get_u16(&r);
    uint16_t flags = neb_get_u16(&r);
    uint32_t hash = neb_get_u32(&r);
    if (file->len < 12) {
        set_err(err, errcap, "truncated .neb header");
        return false;
    }
    if (neb_hash(file->data + 12, file->len - 12) != hash) {
        set_err(err, errcap, "checksum mismatch");
        return false;
    }
    if (version != NEB_VERSION) {
        set_err(err, errcap, "unsupported .neb version");
        return false;
    }
    if (flags != 0) {
        set_err(err, errcap, "unsupported .neb flags");
        return false;
    }

    r.data = file->data + 12;
    r.len = file->len - 12;
    r.pos = 0;
    r.ok = true;

    uint32_t main_chunk = neb_get_u32(&r);
    uint32_t global_count = neb_get_u32(&r);
    uint32_t chunk_count = neb_get_u32(&r);
    uint32_t name_count = neb_get_u32(&r);
    uint32_t method_count = neb_get_u32(&r);
    uint32_t field_count = neb_get_u32(&r);

    bool bad = !r.ok || chunk_count == 0 ||
               chunk_count > NEB_MAX_ITEMS || chunk_count > r.len / 16 ||
               name_count > NEB_MAX_ITEMS || name_count > r.len / 4 ||
               method_count > NEB_MAX_ITEMS || method_count > r.len / 16 ||
               field_count > NEB_MAX_ITEMS || field_count > r.len / 8 ||
               global_count > NEB_MAX_GLOBALS || global_count > r.len ||
               main_chunk >= chunk_count;
    if (bad) {
        set_err(err, errcap, "invalid .neb header");
        return false;
    }

    p->main_chunk = main_chunk;
    p->global_count = global_count;

    bool ok = neb_read_chunks(p, &r, chunk_count, err, errcap) &&
              neb_read_names(p, &r, name_count, err, errcap) &&
              neb_read_methods(p, &r, method_count, err, errcap) &&
              neb_read_fields(p, &r, field_count, err, errcap);
    if (ok && (!r.ok || r.pos != r.len)) {
        set_err(err, errcap, "truncated or trailing data");
        ok = false;
    }
    if (ok && !neb_validate_program(p, err, errcap)) {
        ok = false;
    }
    return ok;
}

#ifndef BLOW_PROFILE_MCU
bool neb_read(Program *p, const char *path, char *err, size_t errcap) {
    NebBuf file;
    if (!neb_load(path, &file)) {
        set_err(err, errcap, "cannot read input file");
        return false;
    }
    bool ok = parse(p, &file, err, errcap);
    neb_buf_free(&file);
    return ok;
}
#endif

bool neb_read_mem(Program *p, const uint8_t *data, size_t len, char *err,
                  size_t errcap) {
    NebBuf file;
    memset(&file, 0, sizeof(file));
    file.ok = true;
    neb_bytes(&file, data, len);
    if (!file.ok) {
        set_err(err, errcap, "out of memory");
        return false;
    }
    bool ok = parse(p, &file, err, errcap);
    neb_buf_free(&file);
    return ok;
}

#ifndef BLOW_PROFILE_MCU
bool neb_is_file(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        return false;
    }
    char magic[4];
    bool ok = fread(magic, 1, 4, f) == 4 && memcmp(magic, "BLOW", 4) == 0;
    fclose(f);
    return ok;
}
#endif
