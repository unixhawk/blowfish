# 11. The X compiler

The X compiler is a C11 program split into small modules. This chapter maps the
source tree, follows a program through the pipeline, and explains how the
compiler keeps its own rules: small files, clear diagnostics, deterministic
output.

## 11.1 Source layout

```
src/
  lexer/      tokens, scanner, keywords, numbers, strings, native blocks
  ast/        arena, node kinds, dumps
  parser/     recursive descent, expressions, statements, types, patterns
  verify/     scopes, types, match, interfaces, mutability, raw gates
  lower/      AST to bytecode, classes, enums, closures, match, device
  opt/        Convolutions: folding, propagation, DCE, jump threading
  bytecode/   opcodes, chunks, program tables, .neb read/write/validate
  vm/         values, stack, frames, GC, tasks, threads, channels, FFI
  gills/      tracked heap, grants, limits
  value/      runtime value helpers, printing, slice elements
  cli/        lex/parse/check/run/build/aot, native sidecar
  aot/        C99 backend
  mcu/        freestanding core profile
  embed/      C embedding API
include/      public headers
ports/        Cortex-M0+ and QEMU board ports
tests/        golden, negative, MCU, native, AOT
book/         this book
```

The compiler’s own rule is at most 200 lines per source file. When a file grows,
a role is extracted. This is why the VM has separate files for GC, channels,
select, device classes, slices, and so on.

## 11.2 Compilation pipeline

`cli_compile` performs:

1. read the source file;
2. lex and parse into an AST;
3. verify names, types, mutability, interfaces, match;
4. lower to bytecode;
5. run Convolutions (optimizations);
6. store the program for `run`/`build`.

`blow check` stops after verification. `blow run` executes the bytecode.
`blow build` serializes it. `blow aot` emits C99 instead of bytecode.

A diagnostic has a code, span, message and optional help. The CLI prints the
source line and a caret. The verifier limits the number of errors to avoid
cascades.

## 11.3 The lexer

The lexer is split by token family:

- `lex_keywords.c` maps words to keywords;
- `lex_num.c` handles decimal/hex/binary/octal and separators;
- `lex_str.c` handles escapes and Unicode escapes;
- `lex_raw.c` scans `native c { ... }` blocks without interpreting C;
- `lex_ops.c` handles operators and punctuation.

It reports invalid characters and unterminated strings with spans. A lexer error
stops the pipeline; the parser never sees a broken token stream.

## 11.4 The parser

The parser is hand-written recursive descent:

- `parser_expr.c` implements precedence climbing;
- `parser_stmt.c` handles statements;
- `parser_decl.c` handles functions, classes, enums, interfaces;
- `parser_control.c` handles `if`, `while`, `for`, `repeat`, `wait`;
- `parser_pattern.c` handles match patterns;
- `parser_type.c` handles type expressions;
- `parser_class.c` handles annotations and fields;
- `parser_enum_iface.c` handles enums and interfaces;
- `parser_args.c` handles calls and named arguments;
- `parser_native.c` handles `native c`.

It uses an arena for nodes and a vector for lists. Depth is bounded to prevent
stack overflow on adversarial input. Errors synchronize at statement boundaries.

## 11.5 The verifier

The verifier is split by concern:

- `verify_scope.c` — scopes and declarations;
- `verify_types.c` — type compatibility and class arguments;
- `verify_expr.c` — expressions and casts;
- `verify_stmt.c` — statements;
- `verify_decl.c` — declarations and builtins;
- `verify_match.c` — patterns and exhaustiveness;
- `verify_assign.c` / `verify_mut.c` — mutability and `val` fields;
- `verify_member.c` — fields and methods;
- `verify_iface.c` — structural interface checks;
- `verify_infer.c` / `verify_ret.c` / `verify_ret_scan.c` — inference;
- `verify_check_type.c` — type syntax.

It records inferred types in the symbol table so later expressions can be
checked without annotations. It rejects:

- undefined names;
- duplicate declarations;
- wrong arity;
- incompatible types;
- non-exhaustive matches;
- foreign enum variants;
- writes to `val`/`const` or `val` fields;
- pointer/device access outside `raw`;
- unsupported casts.

## 11.6 Lowering

`lower_program` pre-registers classes, enums and functions, then emits the main
chunk and function chunks. Files are split by construct:

- `lower_expr.c`, `lower_lit.c` — expressions and literals;
- `lower_stmt.c`, `lower_control.c` — statements and control flow;
- `lower_for.c`, `lower_loop.c` — loops;
- `lower_class.c`, `lower_new.c` — classes and constructors;
- `lower_enum.c`, `lower_match.c` — enums and patterns;
- `lower_try.c`, `lower_assign.c`, `lower_raw.c`;
- `lower_inline.c`, `lower_inline_method.c` — inlining;
- `lower_select.c`, `lower_layout.c` — builtins and layout intrinsics;
- `lower_spawn.c`, `lower_shared.c`, `lower_closure.c` — dynamic constructs.

Lowering emits opcodes and operands, patches jumps, and records constant pools.
It computes class field layouts and stores offsets/sizes/kinds in the program.

## 11.7 Optimizations

Convolutions run on bytecode:

- constant folding (`fold.c`, `fold_eval.c`);
- constant propagation;
- dead code elimination;
- jump threading;
- inlining at lowering time.

Each pass rebuilds the instruction stream when lengths change. Optimizations
must not fold traps, reorder volatile device access, or remove side effects.
`BLOW_OPT_TRACE=1` prints counts.

## 11.8 Bytecode serialization

`neb_write.c` writes the header and tables; `neb_read.c` reads them;
`neb_validate.h` validates untrusted input. The version is a hard boundary.
Deterministic output is tested by building the same source twice and comparing
bytes.

## 11.9 The AOT backend

`src/aot/` emits C99 for a subset:

- `aot.c` — program orchestration, function prototypes, main;
- `aot_expr.c` — expressions;
- `aot_infer.c` — type inference for AOT;
- `aot_stmt.c` — statements;
- `aot_loop.c` — loops and match;
- `aot_list.c` — list literals/index/push/assign;
- `aot_class.c` — class collection, structs, constructors, fields;
- `aot_method.c` — methods;
- `aot_enum.c` — simple enums and variant patterns;
- `aot_builtin.c` — `len`/`str` and string operations.

Unsupported constructs produce `E0400` diagnostics. `blow aot --exe` invokes
`cc -O2` to produce a native binary.

## 11.10 Diagnostics and error codes

Codes are grouped:

- `E01xx` — lexer/parser;
- `E02xx` — names/types/verification;
- `E03xx` — runtime errors (in messages);
- `E04xx` — lowering/unsupported;
- `E05xx` — bytecode/load;
- `E06xx` — channels/closed;
- `E08xx` — thread/ref boundaries;
- `E09xx` — native/link.

A code is stable enough for tests and tooling. The message explains the fix.

## 11.11 Determinism

Determinism requires:

- stable name tables;
- stable field/method order;
- no timestamps in `.neb`;
- fixed endianness;
- deterministic optimization order;
- no hash-map iteration in output.

The test suite builds source twice and compares bytecode bytes. A non-deterministic
compiler makes reproducible builds impossible.

## 11.12 What to remember

- The compiler is C11 and split by role; files stay small.
- Lexer → parser → verifier → lowering → optimizer → bytecode.
- The verifier records inferred types and rejects unsafe constructs.
- Lowering computes layouts and emits stack bytecode.
- Optimizations preserve traps and volatile access.
- AOT shares the front end and emits C99.
- Determinism is tested, not assumed.

Next: [the X bytecode format](12-x-bytecode.md).
