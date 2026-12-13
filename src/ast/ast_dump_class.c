#include <stdio.h>

#include "ast_dump_internal.h"

static void indent(int n, FILE *out) {
    for (int i = 0; i < n; i++) {
        fputs("  ", out);
    }
}

void dump_class_decl(const Ast *ast, NodeId id, int depth, FILE *out) {
    const AstNode *n = &ast->nodes[id];
    indent(depth, out);

    switch (n->kind) {
    case N_CLASS:
        fputs("CLASS ", out);
        dump_str(ast, n->as.class_.name, out);
        if (n->as.class_.repr_c) {
            fputs(" repr(C)", out);
        }
        if (n->as.class_.device) {
            fputs(" device", out);
        }
        if (n->as.class_.is_volatile) {
            fputs(" volatile", out);
        }
        if (n->as.class_.has_endian) {
            fputs(n->as.class_.endian_big ? " endian(big)" : " endian(little)",
                  out);
        }
        if (n->as.class_.interfaces.count) {
            fputs(" from ", out);
            for (uint32_t i = 0; i < n->as.class_.interfaces.count; i++) {
                if (i) {
                    fputs(", ", out);
                }
                dump_str(ast, ast->extra[n->as.class_.interfaces.start + i],
                         out);
            }
        }
        fputc('\n', out);
        dump_children(ast, n->as.class_.fields, depth + 1, out);
        dump_children(ast, n->as.class_.methods, depth + 1, out);
        break;

    case N_FIELD:
        fputs("FIELD ", out);
        dump_str(ast, n->as.field.name, out);
        fputs(": ", out);
        dump_type(ast, n->as.field.type, out);
        fputc('\n', out);
        break;

    case N_INTERFACE:
        fputs("INTERFACE ", out);
        dump_str(ast, n->as.interface_.name, out);
        fputc('\n', out);
        dump_children(ast, n->as.interface_.methods, depth + 1, out);
        break;

    case N_METHOD_SIG:
        fputs("SIG ", out);
        dump_str(ast, n->as.method_sig.name, out);
        fputc('\n', out);
        dump_children(ast, n->as.method_sig.params, depth + 1, out);
        if (n->as.method_sig.has_ret) {
            indent(depth + 1, out);
            fputs("RETURNS ", out);
            dump_type(ast, n->as.method_sig.ret, out);
            fputc('\n', out);
        }
        break;

    default:
        fputs("?\n", out);
        break;
    }
}
