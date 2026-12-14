#include <stdlib.h>
#include <string.h>

#include "lower_internal.h"
#include "slice_elem.h"

int lower_class_find(L *l, StrId name) {
    for (size_t i = 0; i < l->ccount; i++) {
        if (l->classes[i].name == name) {
            return (int)i;
        }
    }
    return -1;
}

static bool field_elem(L *l, TypeId t, uint32_t *size, uint32_t *kind) {
    if (t == BLOW_NONE || t >= l->ast->node_count) return false;
    AstNode *n = &l->ast->nodes[t];
    if (n->kind != N_TYPE_BASE) return false;
    uint32_t len = 0;
    const char *s = ast_str(l->ast, n->as.type.name, &len);
    static const struct { const char *n; uint32_t size, kind; } map[] = {
        {"bool", 1, SLICE_BOOL}, {"i8", 1, SLICE_I8}, {"u8", 1, SLICE_U8},
        {"i16", 2, SLICE_I16}, {"u16", 2, SLICE_U16},
        {"i32", 4, SLICE_I32}, {"u32", 4, SLICE_U32}, {"f32", 4, SLICE_F32},
        {"i64", 8, SLICE_I64}, {"u64", 8, SLICE_U64},
        {"usize", 8, SLICE_USIZE}, {"f64", 8, SLICE_F64},
    };
    for (size_t i = 0; i < sizeof(map) / sizeof(map[0]); i++) {
        size_t m = strlen(map[i].n);
        if (len == m && memcmp(s, map[i].n, m) == 0) {
            *size = map[i].size;
            *kind = map[i].kind;
            return true;
        }
    }
    return false;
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
    uint32_t *offs = (uint32_t *)calloc(c.field_count ? c.field_count : 1,
                                        sizeof(uint32_t));
    uint32_t *fsizes = (uint32_t *)calloc(c.field_count ? c.field_count : 1,
                                          sizeof(uint32_t));
    uint32_t *fkinds = (uint32_t *)calloc(c.field_count ? c.field_count : 1,
                                          sizeof(uint32_t));
    bool layout = offs && fsizes && fkinds;
    uint32_t off = 0, max_align = 1;
    for (uint32_t i = 0; i < c.field_count; i++) {
        NodeId fid = l->ast->extra[n->as.class_.fields.start + i];
        AstNode *f = &l->ast->nodes[fid];
        c.fields[i] = f->as.field.name;
        uint32_t flen = 0;
        const char *fs = ast_str(l->ast, f->as.field.name, &flen);
        c.field_nids[i] = program_add_name(l->prog, fs, flen);
        uint32_t sz = 0, kind = 0;
        if (!layout || !field_elem(l, f->as.field.type, &sz, &kind)) {
            layout = false;
            sz = kind = 0;
        } else {
            off = (off + sz - 1) / sz * sz;
            offs[i] = off;
            fsizes[i] = sz;
            fkinds[i] = kind;
            off += sz;
            if (sz > max_align) max_align = sz;
        }
    }
    uint32_t csize = layout && c.field_count
                         ? (off + max_align - 1) / max_align * max_align : 0;
    for (uint32_t i = 0; i < c.field_count; i++) {
        program_add_field(l->prog, c.class_nid, c.field_nids[i],
                          offs ? offs[i] : 0, fsizes ? fsizes[i] : 0,
                          csize, fkinds ? fkinds[i] : 0);
    }
    free(offs);
    free(fsizes);
    free(fkinds);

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
