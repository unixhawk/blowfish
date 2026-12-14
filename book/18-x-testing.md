# 18. Testing, sanitizers and debugging

A compiler and a VM are infrastructure. Their bugs become other people’s
crashes. This chapter describes the testing strategy, the sanitizer workflow,
and how to debug a failing bytecode program.

## 18.1 The test layers

X’s suite has layers:

1. **lexer** — token streams and errors;
2. **parser** — ASTs and syntax errors;
3. **verifier** — positive and negative diagnostics;
4. **language programs** — stdout against golden files;
5. **inlining and optimization** — same output with passes enabled;
6. **bytecode** — round-trip, determinism, malformed files;
7. **native** — extraction, sidecar linking, ABI diagnostics;
8. **MCU** — core profile, input limits, runtime errors;
9. **embedding** — C API, grants, host functions;
10. **AOT** — generated C compiled with `cc` and run natively;
11. **QEMU** — VM + UART on emulated hardware.

A feature is not “done” until it has a test at the right layer.

## 18.2 Golden tests

A golden test is a source file plus an expected stdout file. The harness runs
the program, captures stdout, and compares. It requires exit 0. Stderr is kept
for diagnosis but not compared for positive tests.

```
tests/lang/01-basic.x
tests/lang/01-basic.expected
```

The harness also builds the `.neb`, runs it, and compares source-built and
file-built output. Determinism is a test, not a hope.

## 18.3 Negative tests

A negative test requires a non-zero exit and a diagnostic. For verifier errors,
the expected file contains the exact message fragment:

```
tests/verify/errors/38-cast-unsupported.x
tests/verify/errors/38-cast-unsupported.expected
```

The point is not only “it fails” but “it fails for the right reason”. A test that
accepts any error can hide a regression.

## 18.4 Timeouts

Every command has a timeout. A hanging test is a failure, not a slow pass. The
harness records timeouts separately, so a deadlock is visible.

## 18.5 ASan, UBSan, LeakSanitizer

`make test-asan` rebuilds the host binaries with:

```
-fsanitize=address,undefined -fno-omit-frame-pointer
```

ASan catches:

- use-after-free;
- buffer overflow;
- double free;
- stack overflow;
- memory leaks (LeakSanitizer).

UBSan catches:

- signed overflow;
- misaligned access;
- invalid shifts;
- null pointer use;
- out-of-bounds array access in some cases.

The MCU image cannot link sanitizers (no libc); it is built separately.

## 18.6 Fuzzing and malformed input

The bytecode loader is an attack surface. The malformed `.neb` tests generate:

- bad magic;
- wrong version;
- bad flags;
- bad checksum;
- truncated header/body;
- chunk/name/global/constant out-of-range;
- jump into the middle of an instruction;
- trailing data.

A fuzzer would be a natural next step; the validator already treats input as
untrusted.

## 18.7 Debugging a VM failure

Checklist:

1. Reproduce with `BLOW_TRACE=1`.
2. Dump the bytecode for the failing chunk.
3. Run without optimizations (`blow run file.x` still optimizes; inspect).
4. Run under ASan.
5. Check GC roots if the failure is value-dependent.
6. Check stack effects if the failure is an opcode error.
7. Check frame bases if the failure is a call/return.
8. Check handler stacks if the failure is an exception.

A minimal reproducer is worth more than a large failing test.

## 18.8 Debugging a native sidecar

- `nm -D out.native.so` — exported symbols;
- `ldd out.native.so` — dependencies;
- `dlopen`/`dlsym` errors;
- ABI version mismatch;
- signature conflicts reported by the C compiler;
- `BLOW_NATIVE_ABI` checks at load.

The bridge includes the native source in one translation unit, so C compiler
errors point at the user’s function.

## 18.9 Debugging the compiler

- `blow lex` for token issues;
- `blow parse` for tree shape;
- `blow check` for verifier errors;
- `blow build` and inspect `.neb` bytes;
- `BLOW_OPT_TRACE` for optimizer changes;
- compare output with optimization disabled by editing the pass list.

A compiler bug is often a missing case in a `switch` or a wrong instruction
length.

## 18.10 Debugging hardware

- compile and link first; check the vector table bytes;
- inspect the ELF with `objdump`/`readelf`;
- check `_estack`, `.data`, `.bss`;
- run under QEMU with `-nographic` and capture stderr;
- UART output is the first sign of life;
- a crash before UART means startup, clocks or memory.

The LM3S6965 QEMU port exists so this loop is possible without a board.

## 18.11 What to remember

- Test each layer where a bug can occur.
- Golden tests compare output; negative tests compare failure reason.
- Timeouts catch deadlocks.
- ASan/UBSan catch memory and arithmetic bugs the language may not.
- The bytecode loader must treat input as hostile.
- Debug by narrowing the stage, not by guessing.
- Hardware debugging starts with the vector table and UART.

Next: [performance: measuring, not guessing](19-x-performance.md).
