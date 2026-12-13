#include <stdio.h>

#include "ast_dump_internal.h"

static void indent(int n, FILE *out) {
    for (int i = 0; i < n; i++) {
        fputs("  ", out);
    }
}

void dump_decl(const Ast *ast, NodeId id, int depth, FILE *out) {
    const AstNode *n = &ast->nodes[id];

    if (n->kind == N_CLASS || n->kind == N_FIELD ||
        n->kind == N_INTERFACE || n->kind == N_METHOD_SIG) {
        dump_class_decl(ast, id, depth, out);
        return;
    }

    indent(depth, out);

    switch (n->kind) {
    case N_PROGRAM:
        fputs("PROGRAM\n", out);
        dump_children(ast, n->as.program.decls, depth + 1, out);
        break;

    case N_USE:
        fputs("USE ", out);
        for (uint32_t i = 0; i < n->as.use_.path.count; i++) {
            if (i) {
                fputs("::", out);
            }
            dump_str(ast, ast->extra[n->as.use_.path.start + i], out);
        }
        if (n->as.use_.has_alias) {
            fputs(" as ", out);
            dump_str(ast, n->as.use_.alias, out);
        }
        fputc('\n', out);
        break;

    case N_VAL:
    case N_VAR:
    case N_CONST:
        fputs(ast_kind_name(n->kind), out);
        fputc(' ', out);
        dump_str(ast, n->as.var.name, out);
        if (n->as.var.has_type) {
            fputs(": ", out);
            dump_type(ast, n->as.var.type, out);
        }
        fputc('\n', out);
        dump_node(ast, n->as.var.init, depth + 1, out);
        break;

    case N_FUNC:
        fputs("FUNC ", out);
        dump_str(ast, n->as.func.name, out);
        fputc('\n', out);
        dump_children(ast, n->as.func.params, depth + 1, out);
        if (n->as.func.has_ret) {
            indent(depth + 1, out);
            fputs("RETURNS ", out);
            dump_type(ast, n->as.func.ret, out);
            fputc('\n', out);
        }
        if (n->as.func.expr_body) {
            indent(depth + 1, out);
            fputs("BODY_EXPR\n", out);
            dump_node(ast, n->as.func.body_expr, depth + 2, out);
        } else {
            dump_node(ast, n->as.func.body, depth + 1, out);
        }
        break;

    case N_PARAM:
        fputs("PARAM ", out);
        dump_str(ast, n->as.param.name, out);
        fputs(": ", out);
        dump_type(ast, n->as.param.type, out);
        fputc('\n', out);
        break;

    case N_ARG:
        fputs("ARG", out);
        if (n->as.arg.has_name) {
            fputc(' ', out);
            dump_str(ast, n->as.arg.name, out);
            fputs(": ", out);
        }
        fputc('\n', out);
        dump_node(ast, n->as.arg.value, depth + 1, out);
        break;

    case N_MAP_ENTRY:
        fputs("ENTRY\n", out);
        dump_node(ast, n->as.map_entry.key, depth + 1, out);
        dump_node(ast, n->as.map_entry.value, depth + 1, out);
        break;

    case N_EXTERN:
        fputs("EXTERN ", out);
        dump_str(ast, n->as.extern_.name, out);
        fputc('\n', out);
        dump_children(ast, n->as.extern_.params, depth + 1, out);
        if (n->as.extern_.has_ret) {
            indent(depth + 1, out);
            fputs("RETURNS ", out);
            dump_type(ast, n->as.extern_.ret, out);
            fputc('\n', out);
        }
        break;

    case N_NATIVE: {
        uint32_t len = 0;
        ast_str(ast, n->as.native_.text, &len);
        fprintf(out, "NATIVE_C %u bytes\n", (unsigned)len);
        break;
    }

    case N_ENUM:
        fputs("ENUM ", out);
        dump_str(ast, n->as.enum_.name, out);
        if (n->as.enum_.has_base) {
            fputs(": ", out);
            dump_type(ast, n->as.enum_.base, out);
        }
        fputc('\n', out);
        dump_children(ast, n->as.enum_.variants, depth + 1, out);
        break;

    case N_VARIANT:
        fputs("VARIANT ", out);
        dump_str(ast, n->as.variant.name, out);
        fputc('\n', out);
        if (n->as.variant.has_value) {
            dump_node(ast, n->as.variant.value, depth + 1, out);
        }
        if (n->as.variant.has_payload) {
            indent(depth + 1, out);
            fputs("PAYLOAD\n", out);
            for (uint32_t i = 0; i < n->as.variant.payload.count; i++) {
                indent(depth + 2, out);
                fputs("TYPE ", out);
                dump_type(ast,
                          (TypeId)ast->extra[n->as.variant.payload.start + i],
                          out);
                fputc('\n', out);
            }
        }
        break;

    default:
        fputs("?\n", out);
        break;
    }
}
