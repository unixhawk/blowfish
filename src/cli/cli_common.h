#ifndef BLOW_CLI_COMMON_H
#define BLOW_CLI_COMMON_H

#include <stddef.h>

#include "diag.h"

char *cli_read_file(const char *path, size_t *out_len);
void  cli_print_escaped(const char *s, size_t n);
void  cli_print_diags(const char *path, DiagList *diags);

#endif /* BLOW_CLI_COMMON_H */
