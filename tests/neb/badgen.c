/* Generates malformed .neb fixtures for tests/neb/02-malformed.sh. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bytecode.h"

typedef struct {
    uint8_t *p;
    size_t   n;
    size_t   cap;
} Buf;

static void put(Buf *b, const void *p, size_t n) {
    if (b->n + n > b->cap) {
        size_t cap = b->cap ? b->cap * 2 : 256;
        while (cap < b->n + n) {
            cap *= 2;
        }
        uint8_t *q = (uint8_t *)realloc(b->p, cap);
        if (!q) {
            exit(3);
        }
        b->p = q;
        b->cap = cap;
    }
    memcpy(b->p + b->n, p, n);
    b->n += n;
}

static void u8(Buf *b, uint8_t v) { put(b, &v, 1); }

static void u16(Buf *b, uint16_t v) {
    u8(b, (uint8_t)v);
    u8(b, (uint8_t)(v >> 8));
}

static void u32(Buf *b, uint32_t v) {
    for (int i = 0; i < 4; i++) {
        u8(b, (uint8_t)(v >> (8 * i)));
    }
}

static uint32_t fnv(const uint8_t *p, size_t n) {
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++) {
        h ^= p[i];
        h *= 16777619u;
    }
    return h;
}

static void write_raw(const char *dir, const char *name, const uint8_t *p,
                      size_t n) {
    char path[512];
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    FILE *f = fopen(path, "wb");
    if (!f) {
        exit(4);
    }
    if (fwrite(p, 1, n, f) != n || fclose(f) != 0) {
        exit(4);
    }
}

static void write_neb(const char *dir, const char *name, const char *magic,
                      uint16_t ver, uint16_t flags, const uint8_t *body,
                      size_t len, uint32_t hdelta) {
    Buf f = {0};
    put(&f, magic, 4);
    u16(&f, ver);
    u16(&f, flags);
    u32(&f, fnv(body, len) + hdelta);
    put(&f, body, len);
    write_raw(dir, name, f.p, f.n);
    free(f.p);
}

static void header(Buf *b, uint32_t globals, uint32_t chunks, uint32_t names,
                   uint32_t methods, uint32_t fields) {
    u32(b, 0);
    u32(b, globals);
    u32(b, chunks);
    u32(b, names);
    u32(b, methods);
    u32(b, fields);
}

static void chunk(Buf *b, const uint8_t *code, uint32_t n, uint32_t ccount,
                  int local) {
    u32(b, n);
    put(b, code, n);
    u32(b, ccount);
    u32(b, 0);
    u32(b, (uint32_t)local);
}

static void simple(const char *dir, const char *name, const uint8_t *code,
                   uint32_t len, uint32_t ccount, int local,
                   uint32_t globals, uint32_t names) {
    Buf b = {0};
    header(&b, globals, 1, names, 0, 0);
    chunk(&b, code, len, ccount, local);
    write_neb(dir, name, "BLOW", 22, 0, b.p, b.n, 0);
    free(b.p);
}

int main(int argc, char **argv) {
    if (argc != 2) {
        return 2;
    }
    const char *dir = argv[1];
    static const uint8_t halt[] = {OP_HALT};
    static const uint8_t konst[] = {OP_CONST, 5, 0, 0, 0};
    static const uint8_t call[] = {OP_CALL, 9, 0, 0, 0, 0, 0, 0, 0};
    static const uint8_t local[] = {OP_GET_LOCAL, 9, 0, 0, 0};
    static const uint8_t invoke[] = {OP_INVOKE, 9, 0, 0, 0, 0, 0, 0, 0};
    static const uint8_t closure[] = {OP_CLOSURE, 0, 0, 0, 0, 5, 0, 0, 0};
    static const uint8_t jump_oob[] = {OP_JUMP, 0xE7, 0x03, 0, 0, OP_HALT};
    static const uint8_t jump_mid[] = {OP_JUMP, 1, 0, 0, 0, OP_HALT};
    static const uint8_t global[] = {OP_GET_GLOBAL, 5, 0, 0, 0};
    Buf head = {0};

    simple(dir, "bad-globals.neb", halt, 1, 0, 0, 0xFFFFFFFFu, 0);
    simple(dir, "const-oob.neb", konst, sizeof(konst), 0, 0, 0, 0);
    simple(dir, "chunk-oob.neb", call, sizeof(call), 0, 0, 0, 0);
    simple(dir, "local-oob.neb", local, sizeof(local), 0, 0, 0, 0);
    simple(dir, "name-oob.neb", invoke, sizeof(invoke), 0, 0, 0, 0);
    simple(dir, "closure-truncated.neb", closure, sizeof(closure), 0, 0, 0,
           0);
    simple(dir, "jump-oob.neb", jump_oob, sizeof(jump_oob), 0, 0, 0, 0);
    simple(dir, "jump-middle.neb", jump_mid, sizeof(jump_mid), 0, 0, 0, 0);
    simple(dir, "global-oob.neb", global, sizeof(global), 0, 0, 1, 0);

    Buf body = {0};
    header(&body, 0, 1, 0, 0, 0);
    chunk(&body, halt, 1, 0, 0);
    write_neb(dir, "bad-magic.neb", "BLAH", 14, 0, body.p, body.n, 0);
    write_neb(dir, "bad-version.neb", "BLOW", 13, 0, body.p, body.n, 0);
    write_neb(dir, "bad-flags.neb", "BLOW", 22, 1, body.p, body.n, 0);
    write_neb(dir, "bad-hash.neb", "BLOW", 22, 0, body.p, body.n, 1);
    write_neb(dir, "truncated-body.neb", "BLOW", 22, 0, body.p, body.n - 3,
              0);
    u8(&body, 0xAA);
    write_neb(dir, "trailing-data.neb", "BLOW", 22, 0, body.p, body.n, 0);
    free(body.p);

    put(&head, "BLOW", 4);
    u16(&head, 22);
    u16(&head, 0);
    write_raw(dir, "truncated-header.neb", head.p, head.n);
    free(head.p);
    return 0;
}
