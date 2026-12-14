#ifndef BLOW_NATIVE_TABLE_H
#define BLOW_NATIVE_TABLE_H

#include <stdbool.h>
#include <stddef.h>

#include "ast.h"
#include "bytecode.h"
#include "native_emit.h"

bool cli_native_table(NBuf *b, const Ast *ast, NodeId program, Program *prog,
                      char *err, size_t errlen);

#endif
