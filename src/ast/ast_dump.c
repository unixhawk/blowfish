#include <stdio.h>

#include "ast_dump_internal.h"

static void indent(int n, FILE *out) {
    for (int i = 0; i < n; i++) {
        fputs("  ", out);
    }
}

void dump_str(const Ast *ast, StrId id, FILE *out) {
    uint32_t len = 0;
    const char *s = ast_str(ast, id, &len);
    fwrite(s, 1, len, out);
}

void dump_type(const Ast *ast, TypeId id, FILE *out) {
    if (id == BLOW_NONE || id >= ast->node_count) {
        fputs("?", out);
        return;
    }
    const AstNode *n = &ast->nodes[id];
    switch (n->kind) {
    case N_TYPE_BASE:
        dump_str(ast, n->as.type.name, out);
        break;
    case N_TYPE_PTR:
        fputs("ptr ", out);
        if (n->as.type.is_volatile) {
            fputs("volatile ", out);
        }
        dump_type(ast, n->as.type.inner, out);
        break;
    case N_TYPE_REF:
        fputs("ref ", out);
        dump_type(ast, n->as.type.inner, out);
        break;
    case N_TYPE_SLICE:
        fputs("slice ", out);
        dump_type(ast, n->as.type.inner, out);
        break;
    case N_TYPE_ATOM:
        fputs("atom ", out);
        dump_type(ast, n->as.type.inner, out);
        break;
    default:
        fputs("?", out);
        break;
    }
}

void dump_children(const Ast *ast, IdRange r, int depth, FILE *out) {
    for (uint32_t i = 0; i < r.count; i++) {
        dump_node(ast, ast->extra[r.start + i], depth, out);
    }
}

void dump_node(const Ast *ast, NodeId id, int depth, FILE *out) {
    if (id == BLOW_NONE || id >= ast->node_count) {
        return;
    }
    if (depth > 1024) {
        fputs("...\n", out);
        return;
    }
    switch (ast->nodes[id].kind) {
    case N_PROGRAM:
    case N_USE:
    case N_VAL:
    case N_VAR:
    case N_CONST:
    case N_FUNC:
    case N_PARAM:
    case N_ARG:
    case N_MAP_ENTRY:
    case N_CLASS:
    case N_FIELD:
    case N_INTERFACE:
    case N_METHOD_SIG:
    case N_EXTERN:
    case N_NATIVE:
    case N_ENUM:
    case N_VARIANT:
        dump_decl(ast, id, depth, out);
        break;

    case N_BLOCK:
    case N_EXPR_STMT:
    case N_ASSIGN:
    case N_RETURN:
    case N_THROW:
    case N_IF:
    case N_WHILE:
    case N_BREAK:
    case N_CONTINUE:
    case N_FOR:
    case N_REPEAT:
    case N_WAIT:
    case N_TRY:
    case N_RAW:
    case N_MATCH:
    case N_MATCH_ARM:
    case N_PAT_WILD:
    case N_PAT_LITERAL:
    case N_PAT_IDENT:
    case N_PAT_VARIANT:
        dump_stmt(ast, id, depth, out);
        break;

    case N_INT:
    case N_FLOAT:
    case N_STRING:
    case N_BOOL:
    case N_NIL:
    case N_IDENT:
    case N_UNARY:
    case N_BINARY:
    case N_CAST:
    case N_CALL:
    case N_MEMBER:
    case N_INDEX:
    case N_LIST:
    case N_MAP:
    case N_RANGE:
        dump_expr(ast, id, depth, out);
        break;

    case N_TYPE_BASE:
    case N_TYPE_PTR:
    case N_TYPE_REF:
    case N_TYPE_SLICE:
    case N_TYPE_ATOM:
        dump_type_node(ast, id, depth, out);
        break;

    case N_ERROR:
        indent(depth, out);
        fputs("ERROR\n", out);
        break;
    }
}

void ast_dump(const Ast *ast, NodeId root, FILE *out) {
    dump_node(ast, root, 0, out);
}
