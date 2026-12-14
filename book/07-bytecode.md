# 7. Bytecode: a portable instruction set

Bytecode is an instruction set for a virtual machine. It sits between source and
machine code: higher-level than assembly, lower-level than an AST, portable
across CPUs, and compact enough to store in a file or flash.

This chapter explains how bytecode is designed, encoded, verified and executed.
X’s `.neb` format is used as the running example.

## 7.1 Why bytecode?

A tree-walking interpreter stores an AST and walks it. That is simple but slow:
every node visit is a pointer chase and a switch. Bytecode flattens the tree into
a linear instruction stream:

- instructions are dense;
- jumps are indices;
- the interpreter loop is small and cache-friendly;
- the format can be serialized, verified and loaded without the parser.

Bytecode also decouples the front end from the runtime. The same `.neb` runs on
a host VM and a freestanding MCU image.

## 7.2 Stack vs register machines

A **stack machine** stores operands on a value stack:

```
push 2
push 3
add        ; pops 2 and 3, pushes 5
```

A **register machine** names registers:

```
load r1, 2
load r2, 3
add  r3, r1, r2
```

Stack bytecode is simpler to generate and compact; register bytecode executes
fewer instructions but has larger encodings and needs register allocation.

X uses a stack machine. The VM has a `Value *stack`, a stack pointer, and
instructions that push/pop.

## 7.3 Instruction encoding

An instruction has an opcode and operands. X encodes:

- 1 byte opcode;
- 32-bit little-endian operands where needed;
- variable-length instructions determined by the opcode.

Examples:

```
OP_CONST      <u32 index>          ; push constants[index]
OP_ADD                              ; pop b, pop a, push a+b
OP_JUMP       <u32 target>          ; set ip = target
OP_JUMP_IF_FALSE <u32 target>       ; pop condition, jump if false
OP_CALL       <u32 chunk> <u32 argc>
OP_INVOKE     <u32 name> <u32 argc>
OP_ENUM_IS    <u32 enum> <u32 variant>
```

A table `bytecode_instr_len(op)` defines the length of each instruction. The
loader and verifier use it to walk the code safely.

### Fixed-width operands

Why 32-bit operands even for small indices? Simplicity and alignment. A
variable-length integer encoding would save bytes but complicate decoding. X
favors a simple, deterministic format.

## 7.4 Constant pools

Literals are not embedded in the instruction stream. They live in a per-chunk
constant pool:

```
constants:
  0: int 42
  1: string "hello"
  2: float 3.5

code:
  OP_CONST 0
  OP_CONST 1
  OP_ADD
```

The pool keeps instructions fixed-size and lets the loader validate indices. It
also allows sharing of identical constants.

## 7.5 Chunks and functions

A chunk is a sequence of instructions plus:

- constant pool;
- arity (parameters);
- local count;
- jump targets;
- optional spans for debugging.

A function is a chunk with a name and an entry index. A program is a collection
of chunks, a main chunk, globals, names, methods and fields.

X’s `.neb` stores all chunks, then the name table, method table and field table.
The main chunk index tells the VM where to start.

## 7.6 Control flow

Jumps are indices into the instruction stream. A conditional jump pops a value
and changes `ip` if the condition is false.

A `while` loop lowers to:

```
loop:
  <condition>
  JUMP_IF_FALSE end
  <body>
  JUMP loop
end:
```

The verifier checks that every jump target is the start of an instruction, not
the middle of an operand. This prevents a malformed file from executing
arbitrary bytes.

## 7.7 Calls and frames

A call instruction names a chunk and an argument count. The VM:

1. checks arity;
2. creates a frame with a base pointer into the stack;
3. sets `ip` to the chunk start;
4. executes until `OP_RETURN`;
5. restores the caller frame and pushes the result.

The stack layout for a function call is:

```
[ ... caller locals ... ][ arg0 ][ arg1 ][ local0 ][ local1 ] ...
                          ^ base
```

The VM computes `local_count` at build time, so it can reserve slots without
scanning the body at runtime.

## 7.8 Dynamic dispatch

A method call carries a name index and an argument count. The VM looks up the
receiver’s class, finds a method with that name, and calls its chunk. If the
receiver is a plain map, it falls back to built-in methods.

This is name-based dispatch, not a vtable. It is flexible and simple; a native
compiler would use a vtable or devirtualization for speed.

## 7.9 Verification before execution

A `.neb` file is untrusted input. The loader validates:

- magic and version;
- checksum;
- chunk indices;
- constant indices;
- local/global slots;
- name indices;
- jump targets;
- instruction boundaries;
- stack discipline (where feasible).

Without validation, a corrupt file could crash the VM or execute outside its
sandbox. X’s validator is part of the loader, not an optional tool.

## 7.10 Serialization and determinism

X’s `.neb` format is:

```
magic "BLOW"
version u16
flags u16
hash u32
main_chunk u32
global_count u32
chunk_count u32
name_count u32
method_count u32
field_count u32
chunks...
names...
methods...
fields...
```

All integers are little-endian. The hash is FNV-1a 32-bit over the body. The
format has no padding and no timestamps, so the same source produces the same
bytes. Determinism is a feature: reproducible builds, stable diffs, reliable
tests.

## 7.11 Versioning

Bytecode changes when opcodes, operand widths or tables change. X bumps the
version and rejects older files instead of guessing. The loader’s version check
is a hard boundary:

```
if (version != NEB_VERSION) error("unsupported .neb version");
```

A version number is cheaper than a compatibility matrix. When the format
stabilizes, the project can add migrations.

## 7.12 Bytecode in flash

On an MCU, the bytecode is read-only data in flash. The VM does not need a file
system; it receives a pointer and a length. This is why X’s MCU image can run
without libc or a loader: the bytecode is linked into the image.

The trade-off is that the program cannot change at runtime. For firmware, that
is usually desirable.

## 7.13 Bytecode vs native code

| Property | Bytecode | Native |
|---|---|---|
| portability | high | target-specific |
| code size | compact | larger |
| startup | load/verify | map/relocate |
| execution | interpreter loop | direct CPU |
| optimization | bytecode-level | full compiler |
| safety | verifier | language + OS |
| debugging | custom | standard tools |

Bytecode is not “slow assembly”; it is a different trade-off. X uses bytecode
for portability and hardware, and C99 AOT for native speed without a VM.

## 7.14 What to remember

- Bytecode is a portable IR with a linear instruction stream.
- Stack machines are simple; register machines are faster but more complex.
- Constant pools keep instructions fixed-size.
- Jumps are indices and must be validated.
- Calls create frames with a base pointer and local slots.
- A loader must verify untrusted bytecode.
- Deterministic serialization enables reproducible builds.
- Versioning is a hard compatibility boundary.
- Bytecode in flash is how X runs on MCU without a file system.

Next: [virtual machines: dispatch, GC, calls](08-virtual-machines.md).
