#include "ast.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void *xrealloc(void *p, size_t n) {
    void *q = realloc(p, n);
    if (!q) {
        fputs("blow: out of memory\n", stderr);
        abort();
    }
    return q;
}

void ast_init(Ast *ast, const char *chunk) {
    memset(ast, 0, sizeof(*ast));
    ast->chunk = chunk;
}

void ast_free(Ast *ast) {
    free(ast->nodes);
    free(ast->extra);
    free(ast->strings);
    memset(ast, 0, sizeof(*ast));
}

NodeId ast_add(Ast *ast, NodeKind kind, BlowfishSpan span) {
    if (ast->node_count == ast->node_cap) {
        size_t cap = ast->node_cap ? ast->node_cap * 2 : 64;
        ast->nodes = (AstNode *)xrealloc(ast->nodes, cap * sizeof(AstNode));
        ast->node_cap = cap;
    }
    NodeId id = (NodeId)ast->node_count++;
    AstNode *n = &ast->nodes[id];
    memset(n, 0, sizeof(*n));
    n->kind = kind;
    n->span = span;
    return id;
}

AstNode *ast_node(Ast *ast, NodeId id) {
    return id < ast->node_count ? &ast->nodes[id] : NULL;
}

AstNode *ast_node_mut(Ast *ast, NodeId id) { return ast_node(ast, id); }

StrId ast_str_add(Ast *ast, const char *s, uint32_t len) {
    for (size_t i = 0; i < ast->str_count; i++) {
        if (ast->strings[i].len == len &&
            (len == 0 || memcmp(ast->strings[i].start, s, len) == 0)) {
            return (StrId)i;
        }
    }
    if (ast->str_count == ast->str_cap) {
        size_t cap = ast->str_cap ? ast->str_cap * 2 : 64;
        ast->strings = (BlowStr *)xrealloc(ast->strings, cap * sizeof(BlowStr));
        ast->str_cap = cap;
    }
    StrId id = (StrId)ast->str_count++;
    ast->strings[id].start = s;
    ast->strings[id].len = len;
    return id;
}

const char *ast_str(const Ast *ast, StrId id, uint32_t *len) {
    if (id >= ast->str_count) {
        if (len) {
            *len = 0;
        }
        return "";
    }
    if (len) {
        *len = ast->strings[id].len;
    }
    return ast->strings[id].start;
}

uint32_t ast_extra_begin(Ast *ast) { return (uint32_t)ast->extra_count; }

void ast_extra_push(Ast *ast, uint32_t value) {
    if (ast->extra_count == ast->extra_cap) {
        size_t cap = ast->extra_cap ? ast->extra_cap * 2 : 64;
        ast->extra = (uint32_t *)xrealloc(ast->extra, cap * sizeof(uint32_t));
        ast->extra_cap = cap;
    }
    ast->extra[ast->extra_count++] = value;
}

IdRange ast_extra_end(Ast *ast, uint32_t start) {
    IdRange r;
    r.start = start;
    r.count = (uint32_t)ast->extra_count - start;
    return r;
}
