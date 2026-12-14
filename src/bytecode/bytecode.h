#ifndef BLOW_BYTECODE_H
#define BLOW_BYTECODE_H

#include <stdint.h>

#include "value.h"

#define BLOW_NO_CHUNK UINT32_MAX

/*
 * Bytecode v0: stack machine, instructions with 32-bit operands.
 * Operands are stored in little-endian order, regardless of the target.
 */

typedef enum {
    OP_CONST,
    OP_NIL,
    OP_TRUE,
    OP_FALSE,
    OP_GET_LOCAL,
    OP_SET_LOCAL,
    OP_GET_GLOBAL,
    OP_SET_GLOBAL,
    OP_ADD,
    OP_SUB,
    OP_MUL,
    OP_DIV,
    OP_MOD,
    OP_NEG,
    OP_LT,
    OP_LE,
    OP_GT,
    OP_GE,
    OP_EQ,
    OP_NE,
    OP_LIST,
    OP_INDEX,
    OP_INDEX_SET,
    OP_LEN,
    OP_MAP,
    OP_MAP_KEY,
    OP_MAP_VAL,
    OP_NOT,
    OP_JUMP,
    OP_JUMP_IF_FALSE,
    OP_CALL,
    OP_RETURN,
    OP_PRINT,
    OP_POP,
    OP_INVOKE,
    OP_INVOKE_STATIC,
    OP_NEW,
    OP_FIELD_GET,
    OP_FIELD_SET,
    OP_NEW_ENUM,
    OP_ENUM_IS,
    OP_ENUM_ARG,
    OP_TRY,
    OP_END_TRY,
    OP_THROW,
    OP_STR,
    OP_BAND,
    OP_BOR,
    OP_BXOR,
    OP_SHL,
    OP_SHR,
    OP_BNOT,
    OP_RANGE,
    OP_GRANT,
    OP_CALL_HOST,
    OP_SPAWN,
    OP_YIELD,
    OP_THREAD,
    OP_CHANNEL,
    OP_SHARED,
    OP_ATOM,
    OP_GET_CAPTURE,
    OP_CLOSURE,
    OP_CALL_VALUE,
    OP_LOCK_BEGIN,
    OP_LOCK_END,
    OP_CAST,
    OP_SELECT,
    OP_DEVICE,
    OP_PTR_CAST,
    OP_HALT
} OpCode;

typedef enum { CAST_I8, CAST_I16, CAST_I32, CAST_I64, CAST_U8, CAST_U16, CAST_U32, CAST_U64, CAST_USIZE, CAST_F32, CAST_F64 } CastKind;

typedef enum {
    M_PUSH,
    M_POP,
    M_LEN,
    M_HAS,
    M_DELETE,
    M_KEYS,
    M_VALUES,
    M_CLEAR,
    M_TRIM,
    M_UPPER,
    M_LOWER,
    M_CONTAINS,
    M_STARTS_WITH,
    M_ENDS_WITH,
    M_SPLIT,
    M_INDEX_OF,
    M_JOIN,
    M_REVERSE,
    M_FIRST,
    M_LAST,
    M_READ,
    M_WRITE,
    M_OFFSET,
    M_SLICE,
    M_PTR,
    M_AWAIT,
    M_SEND,
    M_RECV,
    M_GET,
    M_SET,
    M_ADD,
    M_LOAD,
    M_STORE, M_CLOSE
} MethodId;

typedef struct {
    uint8_t *code;
    uint32_t count;
    uint32_t cap;

    Value   *consts;
    uint32_t ccount;
    uint32_t ccap;

    int arity;
    int local_count;
} Chunk;
typedef struct { const char *s; uint32_t len; } BlowName;

typedef struct { uint32_t class_name, method_name, chunk; int arity; } MethodDesc;
typedef struct {
    uint32_t class_name;
    uint32_t field_name;
    uint32_t offset;     /* byte offset inside the element */
    uint32_t size;       /* field width */
    uint32_t class_size; /* element stride; 0 = no fixed layout */
    uint32_t kind, field_class; /* SliceElem; 255 = class */
} FieldDesc;

typedef struct {
    Chunk   *chunks;
    uint32_t count;
    uint32_t cap;
    uint32_t main_chunk;
    uint32_t global_count;

    BlowName   *names;
    uint32_t    name_count;
    uint32_t    name_cap;

    MethodDesc *methods;
    uint32_t    method_count;
    uint32_t    method_cap;

    FieldDesc *fields;
    uint32_t   field_count;
    uint32_t   field_cap;

    /* Strings owned by the program (loaded from .neb). */
    char   **owned;
    uint32_t owned_count;
    uint32_t owned_cap;
} Program;

char *program_alloc_string(Program *p, uint32_t len);

uint32_t    program_add_name(Program *p, const char *s, uint32_t len);
const char *program_name(Program *p, uint32_t id, uint32_t *len);
uint32_t    program_add_method(Program *p, uint32_t class_name,
                               uint32_t method_name, uint32_t chunk, int arity);
void        program_add_field(Program *p, uint32_t class_name,
                              uint32_t field_name, uint32_t offset,
                              uint32_t size, uint32_t class_size,
                              uint32_t kind, uint32_t field_class);

void program_init(Program *p);
void program_free(Program *p);

uint32_t program_new_chunk(Program *p);
Chunk   *program_chunk(Program *p, uint32_t index);

int  bytecode_instr_len(OpCode op);
void chunk_emit(Chunk *c, uint8_t byte);
void chunk_emit_u32(Chunk *c, uint32_t value);
void chunk_patch_u32(Chunk *c, uint32_t offset, uint32_t value);

uint32_t chunk_add_const(Chunk *c, Value v);

#endif /* BLOW_BYTECODE_H */
