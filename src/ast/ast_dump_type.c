#include <stdio.h>

#include "ast_dump_internal.h"

static void indent(int n, FILE *out) {
    for (int i = 0; i < n; i++) {
        fputs("  ", out);
    }
}

void dump_type_node(const Ast *ast, NodeId id, int depth, FILE *out) {
    indent(depth, out);
    fputs("TYPE ", out);
    dump_type(ast, id, out);
    fputc('\n', out);
}
