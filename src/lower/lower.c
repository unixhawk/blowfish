#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lower_internal.h"
static void *xrealloc(void *p, size_t n) {
    void *q = realloc(p, n);
    if (!q) {
        fputs("blow: out of memory\n", stderr);
        abort();
    }
    return q;
}
void l_scope_push(L *l, Scope *s) {
    memset(s, 0, sizeof(*s));
    s->parent = l->scope;
    l->scope = s;
}

void l_scope_pop(L *l, Scope *s) {
    l->scope = s->parent;
    free(s->binds);
    memset(s, 0, sizeof(*s));
}

Binding *l_lookup_local(Scope *s, StrId name) {
    for (size_t i = 0; i < s->n; i++) {
        if (s->binds[i].name == name) {
            return &s->binds[i];
        }
    }
    return NULL;
}

Binding *l_lookup(L *l, StrId name) {
    for (Scope *cur = l->scope; cur; cur = cur->parent) {
        Binding *b = l_lookup_local(cur, name);
        if (b) {
            return b;
        }
    }
    return NULL;
}
Binding *l_declare(L *l, StrId name) {
    Scope *s = l->scope;
    if (s->n == s->cap) {
        size_t cap = s->cap ? s->cap * 2 : 8;
        s->binds = (Binding *)xrealloc(s->binds, cap * sizeof(Binding));
        s->cap = cap;
    }
    Binding *b = &s->binds[s->n++];
    b->name = name;
    b->type = BLOW_NONE;
    b->depth = l->depth;
    if (l->top_level && s == l->root) {
        b->global = true;
        b->index = (int)l->prog->global_count++;
    } else {
        b->global = false;
        b->index = l->locals++;
    }
    return b;
}

void emit_op(L *l, OpCode op) { chunk_emit(l->chunk, (uint8_t)op); }

void emit_u32(L *l, uint32_t value) { chunk_emit_u32(l->chunk, value); }

void patch_u32(L *l, uint32_t offset, uint32_t value) {
    chunk_patch_u32(l->chunk, offset, value);
}

uint32_t add_const(L *l, Value v) { return chunk_add_const(l->chunk, v); }

void diag_l(L *l, const char *code, BlowfishSpan span, const char *fmt, ...) {
    if (l->max_errors > 0 && l->errors >= l->max_errors) {
        return;
    }
    BlowDiagnostic *d = diag_add(l->diags, BLOW_SEV_ERROR, code, span);
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(d->message, sizeof(d->message), fmt, ap);
    va_end(ap);
    l->errors++;
}

int func_find(L *l, StrId name) {
    for (size_t i = 0; i < l->fcount; i++) {
        if (l->funcs[i].name == name) {
            return (int)i;
        }
    }
    return -1;
}

void func_register(L *l, StrId name, uint32_t chunk, int arity, NodeId node) {
    if (l->fcount == l->fcap) {
        size_t cap = l->fcap ? l->fcap * 2 : 8;
        l->funcs = (FuncEntry *)xrealloc(l->funcs, cap * sizeof(FuncEntry));
        l->fcap = cap;
    }
    FuncEntry *f = &l->funcs[l->fcount++];
    f->name = name;
    f->chunk = chunk;
    f->arity = arity;
    f->node = node;
    f->external = false;
}

bool lower_program(Lowerer *lowerer, NodeId program) {
    L l;
    memset(&l, 0, sizeof(l));
    l.ast = lowerer->ast;
    l.diags = lowerer->diags;
    l.prog = lowerer->prog;
    l.max_errors = lowerer->max_errors > 0 ? lowerer->max_errors : 20;
    l.host_names = lowerer->host_names;
    l.host_arities = lowerer->host_arities;
    l.host_count = lowerer->host_names ? lowerer->host_count : 0;
    AstNode *prog = &l.ast->nodes[program];

    uint32_t main_chunk = program_new_chunk(l.prog);
    l.prog->main_chunk = main_chunk;
    l.cur_class = BLOW_NONE;

    Scope root;
    l_scope_push(&l, &root);
    l.root = &root;
    l.top_level = true;
    lower_register_externs(&l, program);

    /* Pre-pass: chunks for functions and global bindings. */
    for (uint32_t i = 0; i < prog->as.program.decls.count; i++) {
        NodeId id = l.ast->extra[prog->as.program.decls.start + i];
        AstNode *n = &l.ast->nodes[id];
        if (n->kind == N_CLASS) {
            lower_register_class(&l, id);
        } else if (n->kind == N_ENUM) {
            lower_register_enum(&l, id);
        }
    }
    for (uint32_t i = 0; i < prog->as.program.decls.count; i++) {
        NodeId id = l.ast->extra[prog->as.program.decls.start + i];
        AstNode *n = &l.ast->nodes[id];
        if (n->kind == N_FUNC) {
            uint32_t chunk = program_new_chunk(l.prog);
            func_register(&l, n->as.func.name, chunk,
                          (int)n->as.func.params.count, id);
        } else if (n->kind == N_VAL || n->kind == N_VAR ||
                   n->kind == N_CONST) {
            l_declare(&l, n->as.var.name);
        }
    }

    /* Main body. */
    l.chunk = program_chunk(l.prog, main_chunk);
    l.top_level = true;
    for (uint32_t i = 0; i < prog->as.program.decls.count; i++) {
        NodeId id = l.ast->extra[prog->as.program.decls.start + i];
        if (l.ast->nodes[id].kind == N_FUNC) {
            continue;
        }
        compile_stmt(&l, id);
    }
    emit_op(&l, OP_HALT);
    l.chunk->local_count = l.locals;

    /* The functions. */
    l.top_level = false;
    for (uint32_t i = 0; i < prog->as.program.decls.count; i++) {
        NodeId id = l.ast->extra[prog->as.program.decls.start + i];
        if (l.ast->nodes[id].kind == N_FUNC) {
            compile_function(&l, id);
        }
    }

    /* Class methods. */
    lower_compile_class_methods(&l);

    l_scope_pop(&l, &root);
    for (size_t i = 0; i < l.ccount; i++) {
        free(l.classes[i].fields);
        free(l.classes[i].field_nids);
        free(l.classes[i].method_nodes);
        free(l.classes[i].method_chunks);
    }
    free(l.classes);
    for (size_t i = 0; i < l.ecount; i++) {
        free(l.enums[i].variants);
        free(l.enums[i].variant_ids);
        free(l.enums[i].variant_argc);
        free(l.enums[i].variant_numbers);
    }
    free(l.enums);
    free(l.inl_names);
    free(l.ret_jumps);
    free(l.loops);
    free(l.funcs);
    return l.errors == 0;
}
