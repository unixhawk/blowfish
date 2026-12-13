#include "neb_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void reserve(NebBuf *b, size_t extra) {
    if (!b->ok) {
        return;
    }
    if (b->len + extra <= b->cap) {
        return;
    }
    size_t cap = b->cap ? b->cap : 256;
    while (cap < b->len + extra) {
        cap *= 2;
    }
    uint8_t *p = (uint8_t *)realloc(b->data, cap);
    if (!p) {
        b->ok = false;
        return;
    }
    b->data = p;
    b->cap = cap;
}

void neb_u8(NebBuf *b, uint8_t v) {
    reserve(b, 1);
    if (b->ok) {
        b->data[b->len++] = v;
    }
}

void neb_u16(NebBuf *b, uint16_t v) {
    neb_u8(b, (uint8_t)(v & 0xFF));
    neb_u8(b, (uint8_t)(v >> 8));
}

void neb_u32(NebBuf *b, uint32_t v) {
    for (int i = 0; i < 4; i++) {
        neb_u8(b, (uint8_t)(v >> (8 * i)));
    }
}

void neb_i32(NebBuf *b, int32_t v) { neb_u32(b, (uint32_t)v); }

void neb_u64(NebBuf *b, uint64_t v) {
    for (int i = 0; i < 8; i++) {
        neb_u8(b, (uint8_t)(v >> (8 * i)));
    }
}

void neb_bytes(NebBuf *b, const void *p, size_t n) {
    reserve(b, n);
    if (b->ok) {
        memcpy(b->data + b->len, p, n);
        b->len += n;
    }
}

void neb_buf_free(NebBuf *b) {
    free(b->data);
    memset(b, 0, sizeof(*b));
}

uint32_t neb_hash(const uint8_t *p, size_t n) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) {
        h ^= p[i];
        h *= 16777619u;
    }
    return h;
}

#ifndef BLOW_PROFILE_MCU
bool neb_save(const char *path, NebBuf *b) {
    if (!b->ok) {
        return false;
    }
    size_t n = strlen(path) + 5;
    char *tmp = (char *)malloc(n);
    if (!tmp) {
        return false;
    }
    snprintf(tmp, n, "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) {
        free(tmp);
        return false;
    }
    bool ok = fwrite(b->data, 1, b->len, f) == b->len;
    if (ok && fflush(f) != 0) {
        ok = false;
    }
    if (fclose(f) != 0) {
        ok = false;
    }
    if (ok && rename(tmp, path) != 0) {
        ok = false;
    }
    if (!ok) {
        remove(tmp);
    }
    free(tmp);
    return ok;
}

bool neb_load(const char *path, NebBuf *b) {
    memset(b, 0, sizeof(*b));
    FILE *f = fopen(path, "rb");
    if (!f) {
        return false;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return false;
    }
    long n = ftell(f);
    if (n < 0) {
        fclose(f);
        return false;
    }
    rewind(f);
    b->data = (uint8_t *)malloc((size_t)n);
    if (!b->data) {
        fclose(f);
        return false;
    }
    b->len = (size_t)n;
    b->cap = b->len;
    b->ok = fread(b->data, 1, b->len, f) == b->len;
    fclose(f);
    if (!b->ok) {
        neb_buf_free(b);
        return false;
    }
    return true;
}
#endif

static const uint8_t *take(NebRd *r, size_t n) {
    if (!r->ok || n > r->len - r->pos) {
        r->ok = false;
        return NULL;
    }
    const uint8_t *p = r->data + r->pos;
    r->pos += n;
    return p;
}

uint8_t neb_get_u8(NebRd *r) {
    const uint8_t *p = take(r, 1);
    return p ? p[0] : 0;
}

uint16_t neb_get_u16(NebRd *r) {
    const uint8_t *p = take(r, 2);
    return p ? (uint16_t)(p[0] | (p[1] << 8)) : 0;
}

uint32_t neb_get_u32(NebRd *r) {
    const uint8_t *p = take(r, 4);
    if (!p) {
        return 0;
    }
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

int32_t neb_get_i32(NebRd *r) { return (int32_t)neb_get_u32(r); }

uint64_t neb_get_u64(NebRd *r) {
    const uint8_t *p = take(r, 8);
    if (!p) {
        return 0;
    }
    uint64_t v = 0;
    for (int i = 0; i < 8; i++) {
        v |= (uint64_t)p[i] << (8 * i);
    }
    return v;
}

const uint8_t *neb_get_bytes(NebRd *r, size_t n) { return take(r, n); }
