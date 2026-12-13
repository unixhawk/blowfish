#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "verify_internal.h"

void scope_init(Scope *s, Scope *parent) {
    memset(s, 0, sizeof(*s));
    s->parent = parent;
}

void scope_free(Scope *s) {
    free(s->syms);
    memset(s, 0, sizeof(*s));
}

void scope_push(V *v, Scope *s) {
    scope_init(s, v->scope);
    v->scope = s;
}

void scope_pop(V *v, Scope *s) {
    v->scope = s->parent;
    scope_free(s);
}

Sym *scope_find_local(Scope *s, StrId name) {
    for (size_t i = 0; i < s->n; i++) {
        if (s->syms[i].name == name) {
            return &s->syms[i];
        }
    }
    return NULL;
}

Sym *scope_find(Scope *s, StrId name) {
    for (Scope *cur = s; cur; cur = cur->parent) {
        Sym *found = scope_find_local(cur, name);
        if (found) {
            return found;
        }
    }
    return NULL;
}

void diag(V *v, const char *code, BlowfishSpan span, const char *fmt, ...) {
    if (v->quiet || (v->v->max_errors > 0 && v->errors >= v->v->max_errors)) {
        return;
    }
    BlowDiagnostic *d = diag_add(v->v->diags, BLOW_SEV_ERROR, code, span);
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(d->message, sizeof(d->message), fmt, ap);
    va_end(ap);
    v->errors++;
}

void name_at(const Ast *ast, StrId id, char *buf, size_t cap) {
    uint32_t n = 0;
    const char *s = ast_str(ast, id, &n);
    if (cap == 0) {
        return;
    }
    if (n >= cap) {
        n = (uint32_t)cap - 1;
    }
    memcpy(buf, s, n);
    buf[n] = '\0';
}

Sym *declare(V *v, StrId name, SymKind kind, int arity, BlowfishSpan span) {
    Sym *existing = scope_find_local(v->scope, name);
    if (existing) {
        char nb[64];
        name_at(v->ast, name, nb, sizeof(nb));
        diag(v, "E0209", span, "duplicate declaration of `%s`", nb);
        return existing;
    }
    Scope *s = v->scope;
    if (s->n == s->cap) {
        size_t cap = s->cap ? s->cap * 2 : 8;
        Sym *p = (Sym *)realloc(s->syms, cap * sizeof(Sym));
        if (!p) {
            abort();
        }
        s->syms = p;
        s->cap = cap;
    }
    Sym *sym = &s->syms[s->n++];
    sym->name = name;
    sym->kind = kind;
    sym->arity = arity;
    sym->type = BLOW_NONE;
    sym->node = BLOW_NONE;
    sym->span = span;
    sym->has_inferred = false;
    sym->inferred_kind = TY_UNKNOWN;
    sym->inferred_name = BLOW_NONE;
    sym->is_mutable = false;
    return sym;
}
