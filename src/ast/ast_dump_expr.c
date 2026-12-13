#include <stdio.h>

#include "ast_dump_internal.h"
#include "token.h"

static void indent(int n, FILE *out) {
    for (int i = 0; i < n; i++) {
        fputs("  ", out);
    }
}

void dump_expr(const Ast *ast, NodeId id, int depth, FILE *out) {
    const AstNode *n = &ast->nodes[id];
    indent(depth, out);

    switch (n->kind) {
    case N_INT:
    case N_FLOAT:
    case N_STRING:
        fputs(ast_kind_name(n->kind), out);
        fputc(' ', out);
        if (n->kind == N_STRING) {
            fputc('"', out);
            dump_str(ast, n->as.literal.text, out);
            fputc('"', out);
        } else {
            dump_str(ast, n->as.literal.text, out);
        }
        fputc('\n', out);
        break;

    case N_BOOL:
        fputs(n->as.literal.boolean ? "BOOL true\n" : "BOOL false\n", out);
        break;

    case N_NIL:
        fputs("NIL\n", out);
        break;

    case N_IDENT:
        fputs("IDENT ", out);
        dump_str(ast, n->as.ident.name, out);
        fputc('\n', out);
        break;

    case N_UNARY:
        fputs("UNARY ", out);
        fputs(token_kind_name((TokenKind)n->as.unary.op), out);
        fputc('\n', out);
        dump_node(ast, n->as.unary.operand, depth + 1, out);
        break;

    case N_BINARY:
        fputs("BINARY ", out);
        fputs(token_kind_name((TokenKind)n->as.binary.op), out);
        fputc('\n', out);
        dump_node(ast, n->as.binary.lhs, depth + 1, out);
        dump_node(ast, n->as.binary.rhs, depth + 1, out);
        break;

    case N_CAST:
        fputs("CAST ", out);
        dump_type(ast, n->as.cast.type, out);
        fputc('\n', out);
        dump_node(ast, n->as.cast.value, depth + 1, out);
        break;

    case N_CALL:
        fputs("CALL\n", out);
        dump_node(ast, n->as.call.callee, depth + 1, out);
        indent(depth + 1, out);
        fputs("ARGS\n", out);
        dump_children(ast, n->as.call.args, depth + 2, out);
        break;

    case N_MEMBER:
        fputs("MEMBER ", out);
        dump_str(ast, n->as.member.name, out);
        fputc('\n', out);
        dump_node(ast, n->as.member.object, depth + 1, out);
        break;

    case N_INDEX:
        fputs("INDEX\n", out);
        dump_node(ast, n->as.index.object, depth + 1, out);
        dump_node(ast, n->as.index.index, depth + 1, out);
        break;

    case N_LIST:
        fputs("LIST\n", out);
        dump_children(ast, n->as.list.items, depth + 1, out);
        break;

    case N_MAP:
        fputs("MAP\n", out);
        dump_children(ast, n->as.map.entries, depth + 1, out);
        break;

    case N_RANGE:
        fputs(n->as.range.inclusive ? "RANGE_INCL\n" : "RANGE\n", out);
        dump_node(ast, n->as.range.lo, depth + 1, out);
        dump_node(ast, n->as.range.hi, depth + 1, out);
        break;

    default:
        fputs("?\n", out);
        break;
    }
}
