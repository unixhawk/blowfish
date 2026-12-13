#include "parser_internal.h"
void vec_push(Vec *v, uint32_t x) {
    if (v->n == v->cap) {
        size_t cap = v->cap ? v->cap * 2 : 8;
        uint32_t *p = (uint32_t *)realloc(v->v, cap * sizeof(uint32_t));
        if (!p) {
            fputs("blow: out of memory\n", stderr);
            abort();
        }
        v->v = p;
        v->cap = cap;
    }
    v->v[v->n++] = x;
}

IdRange vec_commit(P *p, Vec *v) {
    uint32_t start = ast_extra_begin(p->ast);
    for (size_t i = 0; i < v->n; i++) {
        ast_extra_push(p->ast, v->v[i]);
    }
    IdRange r = ast_extra_end(p->ast, start);
    free(v->v);
    v->v = NULL;
    v->n = 0;
    v->cap = 0;
    return r;
}

void advance(P *p) {
    if (p->has_nxt) {
        p->cur = p->nxt;
        p->has_nxt = false;
    } else {
        p->cur = lexer_next(&p->lx);
    }
    if (p->cur.kind == TK_ERROR && !p->aborted) {
        check_lexer_error(p); /* forwards E0001/E0110 and aborts cleanly */
    }
}

bool enter_depth(P *p) {
    if (p->aborted) {
        return false;
    }
    if (p->depth >= MAX_PARSE_DEPTH) {
        diag_here(p, "E0102", p->cur.span, "nesting too deep");
        p->aborted = true;
        return false;
    }
    p->depth++;
    return true;
}

void leave_depth(P *p) {
    if (p->depth > 0) {
        p->depth--;
    }
}

Token peek1(P *p) {
    if (!p->has_nxt) {
        p->nxt = lexer_next(&p->lx);
        p->has_nxt = true;
        check_lexer_error_token(p, p->nxt);
    }
    return p->nxt;
}

bool at(P *p, TokenKind kind) { return p->cur.kind == kind; }

bool match(P *p, TokenKind kind) {
    if (!at(p, kind)) {
        return false;
    }
    advance(p);
    return true;
}

bool expect(P *p, TokenKind kind, const char *code, const char *what) {
    if (at(p, kind)) {
        advance(p);
        return true;
    }
    diag_here(p, code, p->cur.span, "expected %s, found %s", what,
              token_kind_name(p->cur.kind));
    return false;
}

StrId expect_ident(P *p) {
    if (at(p, TK_IDENT)) {
        StrId s =
            ast_str_add(p->ast, p->cur.start, (uint32_t)p->cur.len);
        advance(p);
        return s;
    }
    diag_here(p, "E0102", p->cur.span, "expected identifier, found %s",
              token_kind_name(p->cur.kind));
    return ast_str_add(p->ast, "?", 1);
}

void skip_newlines(P *p) {
    while (at(p, TK_NEWLINE)) {
        advance(p);
    }
}

bool is_decl_keyword(TokenKind k) {
    switch (k) {
    case TK_KW_PUB:
    case TK_KW_CONST:
    case TK_KW_VAL:
    case TK_KW_VAR:
    case TK_KW_FUNC:
    case TK_KW_FN:
    case TK_KW_CLASS:
    case TK_KW_ENUM:
    case TK_KW_INTERFACE:
    case TK_KW_EXTERN:
    case TK_KW_NATIVE:
    case TK_AT:
        return true;
    default:
        return false;
    }
}

bool is_sync_token(TokenKind k) {
    switch (k) {
    case TK_KW_USE:
    case TK_KW_CONST:
    case TK_KW_VAL:
    case TK_KW_VAR:
    case TK_KW_FUNC:
    case TK_KW_FN:
    case TK_KW_CLASS:
    case TK_KW_ENUM:
    case TK_KW_INTERFACE:
    case TK_KW_EXTERN:
    case TK_KW_NATIVE:
    case TK_KW_PUB:
    case TK_KW_IF:
    case TK_KW_WHILE:
    case TK_KW_FOR:
    case TK_KW_REPEAT:
    case TK_KW_MATCH:
    case TK_KW_TRY:
    case TK_KW_RETURN:
    case TK_KW_BREAK:
    case TK_KW_CONTINUE:
    case TK_KW_THROW:
    case TK_KW_RAW:
    case TK_KW_SPAWN:
    case TK_KW_WAIT:
    case TK_AT:
    case TK_RBRACE:
    case TK_EOF:
        return true;
    default:
        return false;
    }
}

void sync_stmt(P *p) {
    while (!at(p, TK_EOF) && !at(p, TK_RBRACE) && !at(p, TK_NEWLINE) &&
           !is_sync_token(p->cur.kind)) {
        advance(p);
    }
    if (at(p, TK_NEWLINE)) {
        advance(p);
    }
}

void finish_item(P *p) {
    if (at(p, TK_NEWLINE)) {
        advance(p);
        return;
    }
    if (at(p, TK_EOF) || at(p, TK_RBRACE)) {
        return;
    }
    diag_here(p, "E0103", p->cur.span,
              "expected newline after statement, found %s",
              token_kind_name(p->cur.kind));
    sync_stmt(p);
}

/* ─────────────────────────────── types ──────────────────────────── */

