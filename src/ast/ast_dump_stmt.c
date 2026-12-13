#include <stdio.h>

#include "ast_dump_internal.h"
#include "token.h"

static void indent(int n, FILE *out) {
    for (int i = 0; i < n; i++) {
        fputs("  ", out);
    }
}

void dump_stmt(const Ast *ast, NodeId id, int depth, FILE *out) {
    const AstNode *n = &ast->nodes[id];
    indent(depth, out);

    switch (n->kind) {
    case N_BLOCK:
        fputs("BLOCK\n", out);
        dump_children(ast, n->as.block.stmts, depth + 1, out);
        break;

    case N_EXPR_STMT:
        fputs("EXPR_STMT\n", out);
        dump_node(ast, n->as.expr_stmt.expr, depth + 1, out);
        break;

    case N_ASSIGN:
        fputs("ASSIGN ", out);
        fputs(token_kind_name((TokenKind)n->as.assign.op), out);
        fputc('\n', out);
        dump_node(ast, n->as.assign.target, depth + 1, out);
        dump_node(ast, n->as.assign.value, depth + 1, out);
        break;

    case N_RETURN:
        fputs("RETURN\n", out);
        if (n->as.ret.has_value) {
            dump_node(ast, n->as.ret.value, depth + 1, out);
        }
        break;

    case N_THROW:
        fputs("THROW\n", out);
        dump_node(ast, n->as.throw_.value, depth + 1, out);
        break;

    case N_RAW:
        fputs("RAW\n", out);
        dump_node(ast, n->as.raw_.body, depth + 1, out);
        break;

    case N_IF:
        fputs("IF\n", out);
        dump_node(ast, n->as.if_.cond, depth + 1, out);
        indent(depth + 1, out);
        fputs("THEN\n", out);
        dump_node(ast, n->as.if_.then_block, depth + 2, out);
        if (n->as.if_.has_else) {
            indent(depth + 1, out);
            fputs("ELSE\n", out);
            dump_node(ast, n->as.if_.else_stmt, depth + 2, out);
        }
        break;

    case N_WHILE:
        fputs("WHILE\n", out);
        dump_node(ast, n->as.while_.cond, depth + 1, out);
        indent(depth + 1, out);
        fputs("DO\n", out);
        dump_node(ast, n->as.while_.body, depth + 2, out);
        break;

    case N_BREAK:
        fputs("BREAK\n", out);
        break;

    case N_CONTINUE:
        fputs("CONTINUE\n", out);
        break;

    case N_FOR:
        fputs("FOR ", out);
        dump_str(ast, n->as.for_.name, out);
        if (n->as.for_.has_second) {
            fputs(", ", out);
            dump_str(ast, n->as.for_.name2, out);
        }
        fputs(" IN\n", out);
        dump_node(ast, n->as.for_.iterable, depth + 1, out);
        indent(depth + 1, out);
        fputs("DO\n", out);
        dump_node(ast, n->as.for_.body, depth + 2, out);
        break;

    case N_REPEAT:
        fputs("REPEAT\n", out);
        dump_node(ast, n->as.repeat.body, depth + 1, out);
        indent(depth + 1, out);
        fputs("UNTIL\n", out);
        dump_node(ast, n->as.repeat.cond, depth + 2, out);
        break;

    case N_WAIT:
        fputs("WAIT_UNTIL\n", out);
        dump_node(ast, n->as.wait.cond, depth + 1, out);
        break;

    case N_TRY:
        fputs("TRY\n", out);
        dump_node(ast, n->as.try_.body, depth + 1, out);
        indent(depth + 1, out);
        fputs("CATCH ", out);
        dump_str(ast, n->as.try_.catch_name, out);
        fputc('\n', out);
        dump_node(ast, n->as.try_.catch_body, depth + 2, out);
        break;

    case N_MATCH:
        fputs("MATCH\n", out);
        dump_node(ast, n->as.match.scrutinee, depth + 1, out);
        indent(depth + 1, out);
        fputs("ARMS\n", out);
        dump_children(ast, n->as.match.arms, depth + 2, out);
        break;

    case N_MATCH_ARM:
        fputs("ARM\n", out);
        dump_node(ast, n->as.match_arm.pattern, depth + 1, out);
        dump_node(ast, n->as.match_arm.body, depth + 1, out);
        break;

    case N_PAT_WILD:
        fputs("WILD\n", out);
        break;

    case N_PAT_LITERAL:
        fputs("PAT_LITERAL\n", out);
        dump_node(ast, n->as.pat_literal.literal, depth + 1, out);
        break;

    case N_PAT_IDENT:
        fputs("PAT_IDENT ", out);
        dump_str(ast, n->as.pat_ident.name, out);
        fputc('\n', out);
        break;

    case N_PAT_VARIANT:
        fputs("PAT_VARIANT ", out);
        dump_str(ast, n->as.pat_variant.name, out);
        fputc('\n', out);
        dump_children(ast, n->as.pat_variant.args, depth + 1, out);
        break;

    default:
        fputs("?\n", out);
        break;
    }
}
