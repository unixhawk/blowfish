# 12. The X bytecode format

`.neb` is X’s portable bytecode container. This chapter documents the current
format (version 22), the opcode set, the verifier that protects the loader, and
the reasons behind the layout.

The format is an implementation contract. It is versioned; a loader rejects a
file whose version does not match exactly.

## 12.1 Header

All integers are little-endian. There is no padding.

| Field | Bytes | Meaning |
|---|---|---|
| magic | 4 | `BLOW` |
| version | 2 | `22` |
| flags | 2 | `0` |
| hash | 4 | FNV-1a 32-bit over the body |
| main_chunk | 4 | entry chunk index |
| global_count | 4 | number of globals |
| chunk_count | 4 | number of chunks |
| name_count | 4 | name table size |
| method_count | 4 | method table size |
| field_count | 4 | field table size |

The body follows in order: chunks, names, methods, fields.

### Magic and version

The loader checks the magic before anything else, then the version. An unknown
version is a clean error: “unsupported .neb version”. The compiler and loader
are shipped together; no migration is attempted.

### Hash

FNV-1a 32-bit catches truncation and accidental corruption. It is not a
cryptographic signature. A signed format is future work; the book does not
pretend the checksum is security.

## 12.2 Chunks

A chunk contains:

- `code_count` and code bytes;
- constant pool count and constants;
- arity;
- local count.

Constants can be `nil`, `bool`, `int`, `float`, `string`. They are serialized
with a tag and a payload. Strings carry a length and bytes, not a terminator.

### Constants and sharing

The constant pool is per chunk. Identical constants may be duplicated; the
compiler does not rely on interning across chunks. The loader copies strings
into program-owned memory so the VM does not depend on the input buffer after
load.

## 12.3 Names, methods and fields

The name table stores interned strings as `(length, bytes)`. Instructions refer
to names by index, not pointer. This makes the format relocatable and portable.

A method entry is `(class_name, method_name, chunk, arity)`.
A field entry is:

```
(class_name, field_name, offset, size, class_size, kind, field_class)
```

- `offset` is the byte offset inside an instance;
- `size` is the field width;
- `class_size` is the element stride for fixed layouts;
- `kind` is a `SliceElem` code or `255` for a nested class;
- `field_class` is the nested class name id.

These fields power `size_of`/`offset_of`, device views and aggregate slices.

## 12.4 Instruction encoding

An instruction begins with a one-byte opcode. Operands are 32-bit unless noted.
`bytecode_instr_len` defines the total length.

Operand groups:

- no operands: `OP_ADD`, `OP_RETURN`, `OP_HALT`, …
- one `u32`: `OP_CONST`, locals/globals, jumps, field access, `OP_ENUM_ARG`,
  `OP_TRY`, `OP_GET_CAPTURE`, `OP_CALL_VALUE`;
- two `u32`: `OP_CALL`, `OP_INVOKE`, `OP_NEW`, `OP_CALL_HOST`, `OP_SPAWN`,
  `OP_THREAD`;
- three `u32`: `OP_INVOKE_STATIC`, `OP_NEW_ENUM`, `OP_RANGE`;
- `OP_ENUM_IS`: two `u32` (enum id, variant id);
- `OP_SELECT`: one `u32` (argument count);
- `OP_DEVICE`: one `u32` (class name id);
- `OP_CAST` and `OP_PTR_CAST`: one byte (cast kind / element kind).

Jump targets are byte offsets into the chunk. They must point at an instruction
boundary.

## 12.5 Opcode groups

### Stack and locals

`OP_CONST`, `OP_NIL`, `OP_TRUE`, `OP_FALSE`, `OP_POP`, `OP_GET_LOCAL`,
`OP_SET_LOCAL`, `OP_GET_GLOBAL`, `OP_SET_GLOBAL`.

### Arithmetic and logic

`OP_ADD`, `OP_SUB`, `OP_MUL`, `OP_DIV`, `OP_MOD`, `OP_NEG`,
`OP_LT`, `OP_LE`, `OP_GT`, `OP_GE`, `OP_EQ`, `OP_NE`,
`OP_NOT`, `OP_STR`.

### Bitwise

`OP_BAND`, `OP_BOR`, `OP_BXOR`, `OP_SHL`, `OP_SHR`, `OP_BNOT`.

### Collections

`OP_LIST`, `OP_INDEX`, `OP_INDEX_SET`, `OP_LEN`, `OP_MAP`, `OP_MAP_KEY`,
`OP_MAP_VAL`.

### Control flow

`OP_JUMP`, `OP_JUMP_IF_FALSE`, `OP_CALL`, `OP_RETURN`, `OP_PRINT`, `OP_HALT`.

### Objects

`OP_INVOKE`, `OP_INVOKE_STATIC`, `OP_NEW`, `OP_FIELD_GET`, `OP_FIELD_SET`,
`OP_NEW_ENUM`, `OP_ENUM_IS`, `OP_ENUM_ARG`, `OP_DEVICE`.

### Exceptions

`OP_TRY`, `OP_END_TRY`, `OP_THROW`.

### Runtime

`OP_RANGE`, `OP_GRANT`, `OP_CALL_HOST`, `OP_SPAWN`, `OP_YIELD`, `OP_THREAD`,
`OP_CHANNEL`, `OP_SHARED`, `OP_ATOM`, `OP_GET_CAPTURE`, `OP_CLOSURE`,
`OP_CALL_VALUE`, `OP_LOCK_BEGIN`, `OP_LOCK_END`, `OP_CAST`, `OP_SELECT`,
`OP_PTR_CAST`.

## 12.6 Example

Source:

```x
func add(a: i64, b: i64): i64 = a + b
print(add(20, 22))
```

Lowered shape (names and indices illustrative):

```
constants: [ "add", "print", 20, 22 ]
chunk 1 (add):
  GET_LOCAL 0
  GET_LOCAL 1
  ADD
  RETURN
chunk 0 (main):
  CONST 2
  CONST 3
  CALL 1, 2
  PRINT 1
  HALT
```

The exact bytes depend on table ordering, but the shape is stable.

## 12.7 Validation

The loader validates:

- header sizes and counts;
- chunk/constant/local/global/name indices;
- method and field tables;
- jump targets and instruction boundaries;
- `OP_ENUM_IS` name indices;
- `OP_ENUM_ARG` bounds where possible;
- closure capture slots;
- global count limit;
- trailing bytes.

Validation is not optional. A `.neb` file is input from the outside world.

## 12.8 Determinism

The writer emits tables in program order, not hash order. It writes no
timestamps, pointers or environment data. Building the same source twice must
produce identical bytes. Tests compare source-built and file-built programs and
the `.neb` output itself.

## 12.9 Versioning policy

A version bump is required when:

- an opcode is added or removed;
- an operand width changes;
- a table layout changes;
- validation rules change in a way that accepts different files.

Version 22 includes select, device classes, typed pointers, aggregate slice
metadata and field layouts. Older files are rejected.

## 12.10 What to remember

- `.neb` is little-endian, checksummed and versioned.
- Chunks hold code, constants, arity and locals.
- Names, methods and fields are tables of indices.
- Instructions are 1 byte plus 0–12 bytes of operands.
- Field entries carry layout and element metadata.
- The loader validates untrusted bytecode.
- Determinism and version bumps are part of the format contract.

Next: [the X runtime and memory model](13-x-runtime.md).
