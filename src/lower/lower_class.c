#include <stdlib.h>
#include <string.h>

#include "lower_internal.h"

int lower_class_find(L *l, StrId name) {
    for (size_t i = 0; i < l->ccount; i++) {
        if (l->classes[i].name == name) {
            return (int)i;
        }
    }
    return -1;
}

void lower_register_class(L *l, NodeId id) {
    AstNode *n = &l->ast->nodes[id];
    ClassEntry c;
    memset(&c, 0, sizeof(c));
    c.name = n->as.class_.name;
    c.class_node = id;

    uint32_t len = 0;
    const char *s = ast_str(l->ast, c.name, &len);
    c.class_nid = program_add_name(l->prog, s, len);

    c.field_count = n->as.class_.fields.count;
    if (c.field_count) {
        c.fields = (StrId *)calloc(c.field_count, sizeof(StrId));
        c.field_nids = (uint32_t *)calloc(c.field_count, sizeof(uint32_t));
    }
    for (uint32_t i = 0; i < c.field_count; i++) {
        NodeId fid = l->ast->extra[n->as.class_.fields.start + i];
        AstNode *f = &l->ast->nodes[fid];
        c.fields[i] = f->as.field.name;
        uint32_t flen = 0;
        const char *fs = ast_str(l->ast, f->as.field.name, &flen);
        c.field_nids[i] = program_add_name(l->prog, fs, flen);
        program_add_field(l->prog, c.class_nid, c.field_nids[i]);
    }

    c.method_count = n->as.class_.methods.count;
    if (c.method_count) {
        c.method_nodes = (NodeId *)calloc(c.method_count, sizeof(NodeId));
        c.method_chunks = (uint32_t *)calloc(c.method_count, sizeof(uint32_t));
    }
    for (uint32_t i = 0; i < c.method_count; i++) {
        NodeId mid = l->ast->extra[n->as.class_.methods.start + i];
        AstNode *m = &l->ast->nodes[mid];
        uint32_t mlen = 0;
        const char *ms = ast_str(l->ast, m->as.func.name, &mlen);
        uint32_t mnid = program_add_name(l->prog, ms, mlen);
        uint32_t chunk = program_new_chunk(l->prog);
        program_add_method(l->prog, c.class_nid, mnid, chunk,
                           (int)m->as.func.params.count + 1);
        c.method_nodes[i] = mid;
        c.method_chunks[i] = chunk;
    }

    if (l->ccount == l->ccap) {
        size_t cap = l->ccap ? l->ccap * 2 : 4;
        l->classes = (ClassEntry *)realloc(l->classes, cap * sizeof(ClassEntry));
        l->ccap = cap;
    }
    l->classes[l->ccount++] = c;
}

void compile_class_method(L *l, NodeId id, uint32_t chunk) {
    AstNode *n = &l->ast->nodes[id];
    Chunk *c = program_chunk(l->prog, chunk);
    l->chunk = c;
    l->locals = 0;
    c->arity = (int)n->as.func.params.count + 1; /* self + parameters */

    Scope scope;
    l_scope_push(l, &scope);

    StrId self_id = ast_str_add(l->ast, "self", 4);
    l_declare(l, self_id);
    for (uint32_t i = 0; i < n->as.func.params.count; i++) {
        NodeId pid = l->ast->extra[n->as.func.params.start + i];
        AstNode *p = &l->ast->nodes[pid];
        Binding *b = l_declare(l, p->as.param.name);
        b->type = p->as.param.type;
        lower_emit_binding_check(l, b);
    }
    l->cur_ret = n->as.func.has_ret ? n->as.func.ret : BLOW_NONE;

    if (n->as.func.expr_body) {
        compile_expr(l, n->as.func.body_expr);
    } else {
        compile_block(l, n->as.func.body);
        emit_op(l, OP_NIL);
    }
    emit_op(l, OP_RETURN);

    program_chunk(l->prog, chunk)->local_count = l->locals;
    l_scope_pop(l, &scope);
}

void lower_compile_class_methods(L *l) {
    for (size_t i = 0; i < l->ccount; i++) {
        ClassEntry *c = &l->classes[i];
        NodeId saved = l->cur_class;
        l->cur_class = c->class_node;
        for (uint32_t k = 0; k < c->method_count; k++) {
            compile_class_method(l, c->method_nodes[k], c->method_chunks[k]);
        }
        l->cur_class = saved;
    }
}
