#include "bytecode.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void *xrealloc(void *p, size_t n) {
    void *q = realloc(p, n);
    if (!q) {
#ifndef BLOW_PROFILE_MCU
        fputs("blow: out of memory\n", stderr);
#endif
        abort();
    }
    return q;
}

void program_init(Program *p) {
    memset(p, 0, sizeof(*p));
    p->main_chunk = BLOW_NO_CHUNK;
}

void program_free(Program *p) {
    for (uint32_t i = 0; i < p->count; i++) {
        free(p->chunks[i].code);
        free(p->chunks[i].consts);
    }
    free(p->chunks);
    for (uint32_t i = 0; i < p->owned_count; i++) {
        free(p->owned[i]);
    }
    free(p->owned);
    free(p->names);
    free(p->methods);
    free(p->fields);
    memset(p, 0, sizeof(*p));
}

char *program_alloc_string(Program *p, uint32_t len) {
    if (p->owned_count == p->owned_cap) {
        uint32_t cap = p->owned_cap ? p->owned_cap * 2 : 16;
        p->owned = (char **)xrealloc(p->owned, cap * sizeof(char *));
        p->owned_cap = cap;
    }
    char *s = (char *)calloc((size_t)len + 1, 1);
    if (!s) {
#ifndef BLOW_PROFILE_MCU
        fputs("blow: out of memory\n", stderr);
#endif
        abort();
    }
    p->owned[p->owned_count++] = s;
    return s;
}

uint32_t program_add_name(Program *p, const char *s, uint32_t len) {
    for (uint32_t i = 0; i < p->name_count; i++) {
        if (p->names[i].len == len &&
            memcmp(p->names[i].s, s, len) == 0) {
            return i;
        }
    }
    if (p->name_count == p->name_cap) {
        uint32_t cap = p->name_cap ? p->name_cap * 2 : 32;
        p->names = (BlowName *)xrealloc(p->names, cap * sizeof(BlowName));
        p->name_cap = cap;
    }
    p->names[p->name_count].s = s;
    p->names[p->name_count].len = len;
    return p->name_count++;
}

const char *program_name(Program *p, uint32_t id, uint32_t *len) {
    if (id >= p->name_count) {
        if (len) {
            *len = 0;
        }
        return "";
    }
    if (len) {
        *len = p->names[id].len;
    }
    return p->names[id].s;
}

uint32_t program_add_method(Program *p, uint32_t class_name,
                            uint32_t method_name, uint32_t chunk, int arity) {
    if (p->method_count == p->method_cap) {
        uint32_t cap = p->method_cap ? p->method_cap * 2 : 16;
        p->methods =
            (MethodDesc *)xrealloc(p->methods, cap * sizeof(MethodDesc));
        p->method_cap = cap;
    }
    MethodDesc *m = &p->methods[p->method_count];
    m->class_name = class_name;
    m->method_name = method_name;
    m->chunk = chunk;
    m->arity = arity;
    return p->method_count++;
}

void program_add_field(Program *p, uint32_t cname, uint32_t fname, uint32_t off,
                       uint32_t size, uint32_t csize, uint32_t kind, uint32_t fclass) {
    if (p->field_count == p->field_cap) {
        uint32_t cap = p->field_cap ? p->field_cap * 2 : 16;
        p->fields = (FieldDesc *)xrealloc(p->fields, cap * sizeof(FieldDesc)); p->field_cap = cap;
    }
    FieldDesc *f = &p->fields[p->field_count++];
    f->class_name = cname; f->field_name = fname;
    f->offset = off; f->size = size;
    f->class_size = csize; f->kind = kind; f->field_class = fclass;
}
uint32_t program_new_chunk(Program *p) {
    if (p->count == p->cap) {
        uint32_t cap = p->cap ? p->cap * 2 : 8;
        p->chunks = (Chunk *)xrealloc(p->chunks, cap * sizeof(Chunk));
        p->cap = cap;
    }
    Chunk *c = &p->chunks[p->count];
    memset(c, 0, sizeof(*c));
    return p->count++;
}

Chunk *program_chunk(Program *p, uint32_t index) {
    return index < p->count ? &p->chunks[index] : NULL;
}

int bytecode_instr_len(OpCode op) {
    switch (op) {
    case OP_CONST:
    case OP_GET_LOCAL:
    case OP_SET_LOCAL:
    case OP_GET_GLOBAL:
    case OP_SET_GLOBAL:
    case OP_LIST:
    case OP_MAP:
    case OP_JUMP:
    case OP_JUMP_IF_FALSE:
    case OP_PRINT:
    case OP_FIELD_GET:
    case OP_FIELD_SET:
    case OP_ENUM_ARG:
    case OP_TRY:
    case OP_GET_CAPTURE:
    case OP_CALL_VALUE:
        return 5;
    case OP_CALL:
    case OP_INVOKE:
    case OP_NEW:
    case OP_CALL_HOST:
    case OP_SPAWN:
    case OP_THREAD:
        return 9;
    case OP_ENUM_IS: return 9;
    case OP_SELECT:
    case OP_DEVICE:
        return 5;
    case OP_INVOKE_STATIC:
    case OP_NEW_ENUM:
    case OP_RANGE:
        return 13;
    case OP_CAST: case OP_PTR_CAST: return 2;
    default:
        return 1;
    }
}

void chunk_emit(Chunk *c, uint8_t byte) {
    if (c->count == c->cap) {
        uint32_t cap = c->cap ? c->cap * 2 : 64;
        c->code = (uint8_t *)xrealloc(c->code, cap);
        c->cap = cap;
    }
    c->code[c->count++] = byte;
}

void chunk_emit_u32(Chunk *c, uint32_t value) {
    chunk_emit(c, (uint8_t)(value & 0xFF));
    chunk_emit(c, (uint8_t)((value >> 8) & 0xFF));
    chunk_emit(c, (uint8_t)((value >> 16) & 0xFF));
    chunk_emit(c, (uint8_t)((value >> 24) & 0xFF));
}

void chunk_patch_u32(Chunk *c, uint32_t offset, uint32_t value) {
    c->code[offset] = (uint8_t)(value & 0xFF);
    c->code[offset + 1] = (uint8_t)((value >> 8) & 0xFF);
    c->code[offset + 2] = (uint8_t)((value >> 16) & 0xFF);
    c->code[offset + 3] = (uint8_t)((value >> 24) & 0xFF);
}

uint32_t chunk_add_const(Chunk *c, Value v) {
    if (c->ccount == c->ccap) {
        uint32_t cap = c->ccap ? c->ccap * 2 : 8;
        c->consts = (Value *)xrealloc(c->consts, cap * sizeof(Value));
        c->ccap = cap;
    }
    c->consts[c->ccount] = v;
    return c->ccount++;
}
