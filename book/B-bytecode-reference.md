# Appendix B. Bytecode and opcode reference

This appendix is the compact `.neb` reference: header, tables, instruction
lengths and the opcode set for version 22.

## B.1 Header

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | magic `BLOW` |
| 4 | 2 | version `22` |
| 6 | 2 | flags `0` |
| 8 | 4 | FNV-1a hash of the body |
| 12 | 4 | main chunk |
| 16 | 4 | global count |
| 20 | 4 | chunk count |
| 24 | 4 | name count |
| 28 | 4 | method count |
| 32 | 4 | field count |

All values little-endian. Body tables follow in order: chunks, names, methods,
fields.

## B.2 Chunk encoding

```
u32 code_count
u8  code[code_count]
u32 const_count
constant[const_count]
i32 arity
i32 local_count
```

A constant is a tag plus payload: nil, bool, int64, float64, or string
(length + bytes).

## B.3 Name, method, field tables

```
name:   u32 length, bytes
method: u32 class_name, u32 method_name, u32 chunk, i32 arity
field:  u32 class_name, u32 field_name, u32 offset, u32 size,
        u32 class_size, u32 kind, u32 field_class
```

`kind` is a slice element code or `255` for a nested class.

## B.4 Instruction lengths

| Operands | Bytes | Opcodes |
|---|---|---|
| none | 1 | arithmetic, comparison, stack, control, runtime no-arg |
| one byte | 2 | `OP_CAST`, `OP_PTR_CAST` |
| one u32 | 5 | `OP_CONST`, locals/globals, `OP_LIST`, `OP_MAP`, jumps, `OP_PRINT`, fields, `OP_ENUM_ARG`, `OP_TRY`, `OP_GET_CAPTURE`, `OP_CALL_VALUE`, `OP_SELECT`, `OP_DEVICE` |
| two u32 | 9 | `OP_CALL`, `OP_INVOKE`, `OP_NEW`, `OP_CALL_HOST`, `OP_SPAWN`, `OP_THREAD`, `OP_ENUM_IS` |
| three u32 | 13 | `OP_INVOKE_STATIC`, `OP_NEW_ENUM`, `OP_RANGE` |

`OP_CLOSURE` carries a chunk and a capture count, followed by capture slots.

## B.5 Opcodes

### Stack and constants

| Opcode | Operands | Meaning |
|---|---|---|
| `OP_CONST` | const index | push constant |
| `OP_NIL` | — | push nil |
| `OP_TRUE` / `OP_FALSE` | — | push bool |
| `OP_POP` | — | discard top |
| `OP_GET_LOCAL` / `OP_SET_LOCAL` | slot | load/store local |
| `OP_GET_GLOBAL` / `OP_SET_GLOBAL` | slot | load/store global |

### Arithmetic, logic, bitwise

| Opcode | Meaning |
|---|---|
| `OP_ADD` | add/concatenate |
| `OP_SUB` | subtract |
| `OP_MUL` | multiply |
| `OP_DIV` | divide (checked) |
| `OP_MOD` | remainder |
| `OP_NEG` | negate |
| `OP_LT` `OP_LE` `OP_GT` `OP_GE` | comparisons |
| `OP_EQ` `OP_NE` | equality |
| `OP_NOT` | logical not |
| `OP_BAND` `OP_BOR` `OP_BXOR` | bitwise |
| `OP_SHL` `OP_SHR` | shifts |
| `OP_BNOT` | bitwise not |

### Collections

| Opcode | Operands | Meaning |
|---|---|---|
| `OP_LIST` | count | pop N values, push list |
| `OP_INDEX` | — | index list/map |
| `OP_INDEX_SET` | — | store list/map element |
| `OP_LEN` | — | length of string/list/map |
| `OP_MAP` | count | pop N key/value pairs, push map |
| `OP_MAP_KEY` / `OP_MAP_VAL` | — | iterate map key/value |

### Control and calls

| Opcode | Operands | Meaning |
|---|---|---|
| `OP_JUMP` | target | unconditional jump |
| `OP_JUMP_IF_FALSE` | target | pop condition, jump if false |
| `OP_CALL` | chunk, argc | call named function |
| `OP_RETURN` | — | return top |
| `OP_PRINT` | count | print N values |
| `OP_HALT` | — | stop the VM |

### Objects

| Opcode | Operands | Meaning |
|---|---|---|
| `OP_INVOKE` | name, argc | dynamic method call |
| `OP_INVOKE_STATIC` | class, name, argc | static/associated call |
| `OP_NEW` | class, argc | construct class |
| `OP_FIELD_GET` / `OP_FIELD_SET` | name | field access |
| `OP_NEW_ENUM` | enum, variant, argc | construct enum |
| `OP_ENUM_IS` | enum, variant | test tag |
| `OP_ENUM_ARG` | index | payload access |
| `OP_DEVICE` | class | construct device view |

### Exceptions

| Opcode | Operands | Meaning |
|---|---|---|
| `OP_TRY` | target | push handler |
| `OP_END_TRY` | — | pop handler |
| `OP_THROW` | — | throw top value |

### Runtime

| Opcode | Operands | Meaning |
|---|---|---|
| `OP_STR` | — | convert top to string |
| `OP_RANGE` | lo const, hi const, name | build range |
| `OP_GRANT` | — | resolve grant name |
| `OP_CALL_HOST` | name, argc | call registered host function |
| `OP_SPAWN` | chunk, argc | create task |
| `OP_YIELD` | — | cooperative yield |
| `OP_THREAD` | chunk, argc | start OS thread |
| `OP_CHANNEL` | — | create channel |
| `OP_SHARED` | — | create Shared cell |
| `OP_ATOM` | — | create atom |
| `OP_GET_CAPTURE` | slot | load closure capture |
| `OP_CLOSURE` | chunk, count, slots | create closure |
| `OP_CALL_VALUE` | argc | call function value |
| `OP_LOCK_BEGIN` / `OP_LOCK_END` | — | Shared lock callback |
| `OP_CAST` | kind byte | numeric cast |
| `OP_SELECT` | argc | channel select |
| `OP_PTR_CAST` | elem byte | pointer element cast |

## B.6 Validation

The loader checks:

- magic, version, flags, hash;
- table counts and truncation;
- chunk/const/local/global/name indices;
- method/field references;
- jump targets and instruction boundaries;
- closure capture slots;
- enum name indices;
- global count limit;
- trailing bytes.

Invalid bytecode is rejected before execution.

## B.7 Determinism

The writer emits tables in program order and no environment data. Building the
same source twice must produce identical bytes. Tests compare source-built and
file-built output and the `.neb` bytes themselves.

## B.8 Versioning

Version 22 includes select, device classes, typed pointer casts, aggregate
slice metadata and class field layouts. Older files are rejected; there is no
migration path yet.
