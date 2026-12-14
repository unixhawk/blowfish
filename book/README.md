# The X book

**A field guide from source code to silicon.**

X is a small systems language with a bytecode VM, a native C99 backend, a
freestanding core profile, and a hardware port. This book explains not only how
to use it, but how programming languages work underneath: tokens, trees, types,
IR, assembly, bytecode, virtual machines, linkers, memory, concurrency, and the
distance between a source file and a running machine.

> Version: X 0.1 · 26 chapters + appendices · beginner to advanced
> The compiler still lives behind the historical `blow` command and the
> `.neb` bytecode format; the language and project are X.

## How to read this book

The book is written in three layers.

1. **Foundations (chapters 1–8).** What a programming language is, how source
   becomes machine code, what assembly is, how memory and types work, how
   compilers and bytecode VMs are built. No X knowledge is required.
2. **The X language (chapters 9–16).** Syntax, semantics, compiler pipeline,
   bytecode, runtime, concurrency, native code, and hardware.
3. **Engineering (chapters 17–26).** Tooling, testing, performance, FFI,
   operating systems, security, design trade-offs, glossary, exercises, and the
   road ahead.

If you are new to programming languages, read in order. If you already know C
and assembly, start at chapter 3 and jump to chapter 9 when you want the X
specifics. Every chapter ends with a short “what to remember” list.

## The whole stack

```
source text
   │  lexer
   ▼
tokens
   │  parser
   ▼
AST  ──► verifier ──► typed AST
   │
   ▼
lowering
   │
   ▼
bytecode (.neb) ──► VM ──► values, GC, threads, channels
   │
   └──► AOT C99 ──► cc ──► native executable
                         │
                         ▼
                    machine code (ELF)
```

A second path exists for microcontrollers:

```
bytecode in flash ──► freestanding VM ──► UART / MMIO / interrupts
```

## Contents

1. [What is a programming language?](01-what-is-a-language.md)
2. [From source to execution](02-source-to-execution.md)
3. [Assembly, registers and the machine](03-assembly.md)
4. [Memory: stack, heap, alignment, caches](04-memory.md)
5. [Types, values and semantics](05-types.md)
6. [Compilers: the full pipeline](06-compilers.md)
7. [Bytecode: a portable instruction set](07-bytecode.md)
8. [Virtual machines: dispatch, GC, calls](08-virtual-machines.md)
9. [The X language](09-x-language.md)
10. [X syntax and semantics](10-x-syntax.md)
11. [The X compiler](11-x-compiler.md)
12. [The X bytecode format](12-x-bytecode.md)
13. [The X runtime and memory model](13-x-runtime.md)
14. [Concurrency in X](14-x-concurrency.md)
15. [Native code and AOT](15-x-native.md)
16. [Bare metal: MCU, MMIO, interrupts](16-x-hardware.md)
17. [Tooling and the command line](17-x-tooling.md)
18. [Testing, sanitizers and debugging](18-x-testing.md)
19. [Performance: measuring, not guessing](19-x-performance.md)
20. [FFI, linking and the C ABI](20-x-ffi.md)
21. [Operating systems and X](21-operating-systems.md)
22. [Security and trust boundaries](22-security.md)
23. [Design trade-offs](23-design.md)
24. [Glossary](24-glossary.md)
25. [Exercises](25-exercises.md)
26. [The road ahead](26-future.md)

Appendices:

A. [Language reference](A-language-reference.md)
B. [Bytecode and opcode reference](B-bytecode-reference.md)
C. [CLI, environment and build reference](C-cli-and-environment.md)

## Conventions

- **In plain words** boxes give the intuition before the details.
- **Gotcha** boxes describe mistakes that cost real debugging time.
- Code is X unless a chapter is explicitly about C, assembly or another
  language.
- The historical executable is still `blow`, and bytecode files still end in
  `.neb`. The book uses “X” for the language and project.
- The book is intentionally implementation-first: every claim points at a file,
  a command, or a measurement you can reproduce.

## What X is not

X is not a finished product. It is a working language, compiler, VM and hardware
port with a verified test suite. The book is honest about the parts that are
still missing, because a language book that hides its limits teaches the wrong
lesson.

Start with [chapter 1](01-what-is-a-language.md).
