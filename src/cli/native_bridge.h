#ifndef BLOW_NATIVE_BRIDGE_H
#define BLOW_NATIVE_BRIDGE_H

#include <stdbool.h>
#include <stddef.h>

#include "ast.h"
#include "bytecode.h"
#include "diag.h"

/* Builds a C bridge exposing every extern declaration through a uniform
 * BlowfishValue ABI. Returns false and fills err on unsupported types. */
bool cli_bridge_generate(const Ast *ast, NodeId program, Program *prog,
                         const char *native_include, char **out,
                         size_t *out_len, char *err, size_t errlen);

/* Maps C compiler/linker output to E0902/E0903 when possible. */
bool cli_native_diag(const Ast *ast, NodeId program, DiagList *diags,
                     const char *output);

#endif /* BLOW_NATIVE_BRIDGE_H */
