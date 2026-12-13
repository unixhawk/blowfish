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
    for (size_t i = 0; i < ast->owned_count; i++) {
        free(ast->owned[i]);
    }
    free(ast->owned);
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

static int hex_val(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

static uint32_t put_utf8(char *out, uint32_t cp) {
    if (cp > 0x10FFFF) {
        cp = 0xFFFD;
    }
    if (cp <= 0x7F) {
        out[0] = (char)cp;
        return 1;
    }
    if (cp <= 0x7FF) {
        out[0] = (char)(0xC0 | (cp >> 6));
        out[1] = (char)(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp <= 0xFFFF) {
        out[0] = (char)(0xE0 | (cp >> 12));
        out[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
        out[2] = (char)(0x80 | (cp & 0x3F));
        return 3;
    }
    out[0] = (char)(0xF0 | (cp >> 18));
    out[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
    out[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
    out[3] = (char)(0x80 | (cp & 0x3F));
    return 4;
}

StrId ast_str_decode(Ast *ast, const char *s, uint32_t len) {
    char *buf = (char *)malloc(len ? len : 1);
    if (!buf) {
        fputs("blow: out of memory\n", stderr);
        abort();
    }
    uint32_t n = 0;
    for (uint32_t i = 0; i < len; i++) {
        char c = s[i];
        if (c != '\\' || i + 1 >= len) {
            buf[n++] = c;
            continue;
        }
        char e = s[++i];
        switch (e) {
        case 'n': buf[n++] = '\n'; break;
        case 't': buf[n++] = '\t'; break;
        case 'r': buf[n++] = '\r'; break;
        case '\\': buf[n++] = '\\'; break;
        case '"': buf[n++] = '"'; break;
        case '0': buf[n++] = '\0'; break;
        case 'x': {
            int hi = i + 1 < len ? hex_val(s[i + 1]) : -1;
            int lo = i + 2 < len ? hex_val(s[i + 2]) : -1;
            if (hi >= 0 && lo >= 0) {
                buf[n++] = (char)((hi << 4) | lo);
                i += 2;
            } else {
                buf[n++] = 'x';
            }
            break;
        }
        case 'u': {
            uint32_t cp = 0;
            if (i + 1 < len && s[i + 1] == '{') {
                i++;
                while (i + 1 < len && s[i + 1] != '}') {
                    int h = hex_val(s[++i]);
                    if (h < 0) {
                        break;
                    }
                    cp = (cp << 4) | (uint32_t)h;
                }
                if (i + 1 < len && s[i + 1] == '}') {
                    i++;
                }
            }
            n += put_utf8(buf + n, cp);
            break;
        }
        default: buf[n++] = e; break;
        }
    }
    if (ast->owned_count == ast->owned_cap) {
        size_t cap = ast->owned_cap ? ast->owned_cap * 2 : 16;
        ast->owned = (char **)xrealloc(ast->owned, cap * sizeof(char *));
        ast->owned_cap = cap;
    }
    ast->owned[ast->owned_count++] = buf;
    return ast_str_add(ast, buf, n);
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
