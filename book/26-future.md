# 26. The road ahead

A language is never finished; it becomes trustworthy by accumulating verified
behavior. This chapter is the honest roadmap: what exists, what is missing, and
what would make X better rather than merely bigger.

## 26.1 What exists today

- lexer, parser, verifier, lowering, optimizer;
- bytecode v22, deterministic, validated at load;
- VM with GC, tasks, threads, channels, `Shared`, atoms, closures;
- native C FFI and sidecar ABI v4;
- fixed-width integers, pointers, slices, grants;
- layout intrinsics, `@device` MMIO, typed pointers;
- no-GC core profile;
- Cortex-M0+ image (compiled) and LM3S6965 QEMU execution;
- AOT C99 backend for primitives, strings, lists, classes, simple enums and
  payload enums;
- 243 automated checks, ASan/UBSan/Leak clean;
- this book.

## 26.2 What is missing in AOT

- payload enums with class or multi-value payloads;
- interfaces and dynamic dispatch;
- exceptions;
- FFI;
- tasks, channels, `Shared`, atoms;
- maps, closures, `any`-heavy code;
- device classes, pointers, slices;
- nested classes and string slices;
- ownership management for strings/lists (currently allocated, not freed);
- a direct/LLVM backend.

## 26.3 What is missing in the VM

- channel cancellation/select-with-context;
- catchable memory-limit errors;
- a generational or concurrent GC;
- a real module system;
- a package manager;
- a stable ABI promise;
- signed `.neb`;
- a debugger and disassembler command;
- fuzzing infrastructure.

## 26.4 What is missing in hardware

- RP2040 validated on a real board;
- interrupt-driven UART/DMA;
- SysTick/time API;
- multicore;
- a second real board;
- fault handlers and watchdog;
- cache/barrier model for DMA.

## 26.5 What would make X better

1. **A direct backend.** C99 is a bridge; LLVM or a machine-code backend would
   remove the C middle layer.
2. **Ownership in AOT.** The generated runtime needs arenas or reference
   counting, not leaks.
3. **Payload enums everywhere.** The VM supports them; AOT does not.
4. **Concurrency in AOT.** A pthread-based runtime for threads/channels would
   let native tools use the same model.
5. **A real OS project.** X is a language, not a kernel; the OS needs its own
   design, capabilities and drivers.
6. **A stable, signed bytecode format.** Versioning is not security.
7. **A debugger.** Breakpoints, stepping, stack traces and variable inspection.
8. **A package/module system.** Without one, reuse is manual.

## 26.6 What not to do

- Do not add features without tests.
- Do not claim safety that is not enforced.
- Do not hide allocation or synchronization.
- Do not break deterministic bytecode for a micro-optimization.
- Do not add a dependency that the core profile cannot afford.
- Do not confuse “compiles” with “runs on hardware”.

## 26.7 How to contribute

- Pick a layer and read its tests.
- Reproduce a bug with a minimal program.
- Add a failing test before the fix.
- Run `make test` and `make test-asan`.
- Update the book when semantics change.
- Keep files small and diagnostics clear.

A language is a long conversation between its users, its tests and its
implementation. This book is one side of that conversation. The other side is
the code you write next.

## 26.8 The last word

Programming languages are tools for thought. They shape what we notice, what we
can express, and what we can prove. X is small on purpose: a VM small enough to
understand, a bytecode format small enough to validate, a hardware port small
enough to run without an operating system, and a native path small enough to
inspect.

The goal is not to be the biggest language. The goal is to be a language whose
behavior you can explain, whose failures you can diagnose, and whose path from
source to silicon you can follow.

That is the book. Now go read the tests.
