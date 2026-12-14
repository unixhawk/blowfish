#ifndef BLOW_NEB_H
#define BLOW_NEB_H

#include <stdbool.h>
#include <stddef.h>

#include "bytecode.h"

/*
 * .neb v20 format — deterministic, little-endian, no padding.
 * magic "BLOW", version u16, flags u16, hash FNV-1a u32, then the body.
 */

bool neb_write(const Program *p, const char *path, char *err, size_t errcap);
bool neb_read(Program *p, const char *path, char *err, size_t errcap);
bool neb_read_mem(Program *p, const uint8_t *data, size_t len, char *err,
                  size_t errcap);
bool neb_is_file(const char *path);

#endif /* BLOW_NEB_H */
