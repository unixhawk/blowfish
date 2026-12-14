#ifndef BLOW_NATIVE_CC_H
#define BLOW_NATIVE_CC_H

#include <stdbool.h>

/* Compiles the bridge into so_path and captures compiler output in *log_out.
 * BLOW_CC names the compiler executable only (no flags or shell syntax).
 * Returns true on success; the caller owns *log_out. */
bool cli_native_link(const char *so_path, const char *bridge,
                     char **log_out);
bool cli_native_exe(const char *c_path, const char *exe_path,
                    char **log_out);

#endif /* BLOW_NATIVE_CC_H */
