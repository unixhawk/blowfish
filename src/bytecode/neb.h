#ifndef BLOW_NEB_H
#define BLOW_NEB_H

#include <stdbool.h>
#include <stddef.h>

#include "bytecode.h"

/*
 * Format .neb v1 — determinist, little-endian, fără padding.
 * magic "BLOW", version u16, flags u16, hash FNV-1a u32, apoi corpul.
 */

bool neb_write(const Program *p, const char *path, char *err, size_t errcap);
bool neb_read(Program *p, const char *path, char *err, size_t errcap);
bool neb_is_file(const char *path);

#endif /* BLOW_NEB_H */
