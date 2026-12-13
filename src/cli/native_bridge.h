#ifndef BLOW_NATIVE_BRIDGE_H
#define BLOW_NATIVE_BRIDGE_H

#include <stdbool.h>
#include <stddef.h>

#include "ast.h"

/* Builds a C bridge exposing every extern declaration through a uniform
 * BlowfishValue ABI. Returns false and fills err on unsupported types. */
bool cli_bridge_generate(const Ast *ast, NodeId program, char **out,
                         size_t *out_len, char *err, size_t errlen);

#endif /* BLOW_NATIVE_BRIDGE_H */
