#ifndef BLOW_NEB_INTERNAL_H
#define BLOW_NEB_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "bytecode.h"

typedef struct {
    uint8_t *data;
    size_t   len;
    size_t   cap;
    bool     ok;
} NebBuf;

void neb_u8(NebBuf *b, uint8_t v);
void neb_u16(NebBuf *b, uint16_t v);
void neb_u32(NebBuf *b, uint32_t v);
void neb_i32(NebBuf *b, int32_t v);
void neb_u64(NebBuf *b, uint64_t v);
void neb_bytes(NebBuf *b, const void *p, size_t n);
void neb_buf_free(NebBuf *b);

bool neb_save(const char *path, NebBuf *b);
bool neb_load(const char *path, NebBuf *b);
uint32_t neb_hash(const uint8_t *p, size_t n);

typedef struct {
    const uint8_t *data;
    size_t         len;
    size_t         pos;
    bool           ok;
} NebRd;

uint8_t        neb_get_u8(NebRd *r);
uint16_t       neb_get_u16(NebRd *r);
uint32_t       neb_get_u32(NebRd *r);
int32_t        neb_get_i32(NebRd *r);
uint64_t       neb_get_u64(NebRd *r);
const uint8_t *neb_get_bytes(NebRd *r, size_t n);

bool neb_read_chunks(Program *p, NebRd *r, uint32_t count, char *err,
                     size_t errcap);
bool neb_read_names(Program *p, NebRd *r, uint32_t count, char *err,
                    size_t errcap);
bool neb_read_methods(Program *p, NebRd *r, uint32_t count, char *err,
                      size_t errcap);
bool neb_read_fields(Program *p, NebRd *r, uint32_t count, char *err,
                     size_t errcap);

#endif /* BLOW_NEB_INTERNAL_H */
