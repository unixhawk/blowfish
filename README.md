# X

**A low-level systems language with optional managed layers, compiled on the
host and executed by a small deterministic VM.**

> **Status:** v0.1 MVP · **263 checks** (182 golden + 81 scripts) · `.neb` v22<br>
> **Host:** Linux/POSIX · **Core profile:** freestanding static x86-64<br>
> **License:** TBD

X is designed for two environments that usually pull in opposite
directions: a host application where iteration speed matters, and a small
device where every byte and every dependency matters. The source is compiled on
the host; the device only receives bytecode and a tiny VM.

It is not a mockup and it is not production-ready. This document describes what
exists, how to run it, what is verified, and what is still missing.

## Naming

X is the language and project name. The historical `blow` executable, `.neb`
format, `BLOW_*` macros and `blow_*` C API keep their names in this source tree;
renaming the CLI and ABI is a separate migration.

---

> **Book:** [The X book](book/README.md) — a 16-part from-zero course, 26 chapters
> and reference appendices, from “what is a computer” to assembly, bytecode, VMs,
> AOT, hardware and operating systems. Run `make book` and open
> `http://127.0.0.1:9797/`.

## Contents

- [The X book](book/README.md)
- [Overview](#overview)
- [Status at a glance](#status-at-a-glance)
- [Language at a glance](#language-at-a-glance)
- [Feature matrix](#feature-matrix)
- [Getting started](#getting-started)
- [Command-line tools](#command-line-tools)
- [Execution model](#execution-model)
- [Profiles](#profiles)
- [Language tour](#language-tour)
- [Concurrency](#concurrency)
- [Native C boundary](#native-c-boundary)
- [Memory and Gills](#memory-and-gills)
- [Bytecode and determinism](#bytecode-and-determinism)
- [C embedding](#c-embedding)
- [Errors and diagnostics](#errors-and-diagnostics)
- [Testing and quality gates](#testing-and-quality-gates)
- [Contributing](#contributing)
- [Repository layout](#repository-layout)
- [Limitations and non-goals](#limitations-and-non-goals)
- [Roadmap](#roadmap)
- [Documentation](#documentation)
- [Name and license](#name-and-license)

---

## Overview

X starts from a low-level core:

- fixed-width integers (`i8`…`i64`, `u8`…`u64`, `usize`, `f32`, `f64`);
- explicit bitwise operators and range checks;
- host-granted memory, byte pointers, slices and an explicit `raw { }` gate;
- a native boundary for C (`extern func`, `native c`, sidecar linking).

On top of that core, optional layers provide:

- strings, lists and insertion-ordered maps;
- classes with fields, methods and interfaces;
- payload enums and exhaustive `match`;
- `try` / `catch` / `throw`;
- closures and higher-order calls;
- cooperative tasks, preemption, POSIX threads, channels, `Shared` and `atom`;
- a mark-and-sweep GC and a size-tracked heap (Gills).

The split is deliberate. A profile can keep the low-level core and remove
features it cannot afford. Today the freestanding core profile is the first
step in that direction; it is not yet a board port.

### Design goals

1. **Compile once on the host, execute on the device.** The parser and compiler
   never need to run on the target.
2. **Deterministic by default.** No unspecified evaluation order. Single-thread
   programs produce the same output and the same `.neb` bytes.
3. **No hidden magic.** Explicit conversions, explicit memory access, explicit
   sharing between threads.
4. **Small, reviewable units.** Source files stay at or below 200 lines;
   every component has one job, and every delivered slice has a golden test.
5. **Honest documentation.** Unimplemented features are listed as
   unimplemented, not implied.

### What this is not

- Not a replacement for a mature compiler or a stable ABI.
- Not a borrow-checked language: there are no lifetimes or ownership proofs.
- Not an optimizing native-code compiler. X emits bytecode and a small
  set of bytecode-level optimizations.
- Not yet a validated MCU toolchain. The reference image targets x86-64 Linux;
  the Cortex-M0+ port has a linker script, startup, UART0 and embedded bytecode,
  but has not been run on hardware or in an emulator.
- Not a package ecosystem yet. Cubes, manifests and capabilities are on the
  roadmap.

---

## Status at a glance

| Item | Value |
|---|---|
| Version | `0.1.0` (v0.1 MVP) |
| Automated checks | **182** golden + **60** script assertions |
| Toolchain build | clean with `-Wall -Wextra -Werror` |
| Sanitizers | ASan + UBSan + LeakSanitizer clean |
| Bytecode | `.neb` **v22**, deterministic, FNV-1a checksum |
| Host platform | Linux/POSIX (pthreads, `dlopen` for native sidecars) |
| Core profile | freestanding static x86-64, no libc, no pthread |
| Largest source file | **200 lines** |
| External dependencies | none beyond a C11 compiler, `make` and the host libc |

**Implemented and tested:** lexer, parser, verifier, lowering, optimizer,
bytecode, VM, GC, classes, enums, interfaces, exceptions, collections, Gills
grants and pointers, tasks, preemption, POSIX threads, channels, `Shared`,
atomics, closures, layout intrinsics, host functions, `extern func`, `native c`
extraction and linking, the C embedding API, the freestanding core profile.

**Not implemented yet:** value semantics for classes, list/map elements in
native slice types, on-hardware validation of the Cortex-M0+ image, cubes,
`.neb` signing, and embedding execution limits/JSON errors.

---

## Language at a glance

- `.x` source files.
- Newline-terminated statements; no semicolons.
- `val` for immutable bindings, `var` for mutable bindings.
- Functions with block or expression bodies.
- Classes with named-field constructors, methods and `from` interfaces.
  No inheritance.
- Tagged enums and exhaustive `match`.
- `try` / `catch` / `throw`.
- `while`, `for … in`, `repeat … until`, `break`, `continue`.
- `raw { }` for direct memory access; `grant("name")` for host memory.
- Concurrency: `spawn`, `await`, `yield`, `thread`, `join`, `channel`,
  `Shared`, `atom`.
- Native boundary: `extern func` and `native c { }`.

The verifier rejects missing names, wrong arities, duplicate declarations,
incompatible types, incomplete interfaces, non-exhaustive `match`, and
mutations through immutable bindings.

---

## Feature matrix

Legend: **✅** implemented and tested · **🟡** partial or with documented
limits · **❌** not implemented.

### Language and type system

| Feature | Status | Notes |
|---|---|---|
| `val` / `var` / `const`, functions | ✅ | expression or block bodies |
| Fixed-width integers, `usize`, `f32`/`f64` | ✅ | range checks at init, assign, params, returns |
| Bitwise `& \| ^ << >> ~` and compound forms | ✅ | |
| Classes, fields, methods, `self` | ✅ | reference semantics |
| Named-field constructors | ✅ | `Point(x: 1, y: 2)` |
| Interfaces and `from` | ✅ | nominal declaration, structural checking |
| Payload enums | ✅ | integer-backed enums too |
| Exhaustive `match` | ✅ | nested sub-patterns supported |
| `try` / `catch` / `throw` | ✅ | unwinds across frames |
| `while`, `for … in`, `repeat … until`, `wait until` | ✅ | `wait until` yields between checks |
| Strings, lists, maps | ✅ | insertion-ordered maps |
| String and list methods | ✅ | `trim`, `split`, `join`, `contains`, … |
| Closures and function values | ✅ | by-value captures, one lexical level |
| `as` conversions | ✅ | checked numeric casts, `OP_CAST` |
| Layout intrinsics | ✅ | `size_of`/`align_of`/`offset_of` on fixed layouts |
| `@device` / MMIO | ✅ | device classes over grants or raw addresses |
| `volatile` device access | ✅ | every device field is a direct load/store |
| Typed pointers | ✅ | `ptr u32`/`ptr u16`/… with element-scaled arithmetic |
| Cortex-M0+ IRQ dispatch | 🟡 | NVIC install/enable/disable; not run on hardware |
| Deterministic no-GC profile | ✅ | core/MCU disables collection; host via `BLOW_NO_GC=1` |
| AOT core (C99) | 🟡 | primitives, strings, int lists, classes, simple enums |

### Memory and runtime

| Feature | Status | Notes |
|---|---|---|
| Mark-and-sweep GC | ✅ | script heap, stop-the-world |
| Gills size-tracked heap | ✅ | used, peak, optional limit |
| Host grants | ✅ | `blow_grant` / `blow_revoke` |
| Byte pointers and arithmetic | ✅ | offsets into grants, generation checks |
| Slices | ✅ | byte views over a grant |
| `raw { }` access gate | ✅ | `read`/`write`/`ptr` outside `raw` → `E0210` |
| Per-thread Gills heaps | ✅ | `thread` gets its own VM+heap |
| `Shared` of classes/containers | ✅ | deep copies; views are zero-copy and locked |

### Concurrency

| Feature | Status | Notes |
|---|---|---|
| `spawn` / `await` | ✅ | deferred task, cached result |
| `yield()` | ✅ | gives up the remaining timeslice |
| Preemption | ✅ | deterministic instruction quantum, FIFO |
| `thread` / `join` | ✅ | POSIX, isolated VM/Gills |
| Channels | ✅ | primitives/strings, `close`, `select` with send/default/timeout |
| `Shared` | ✅ | mutex + deep copies, `lock(f)`; zero-copy locked views |
| `atom` | 🟡 | bool/int/float `load`/`store`, explicit orderings |
| Channels/Shared across threads | ✅ | handles are shareable; values are copied |

### Native boundary

| Feature | Status | Notes |
|---|---|---|
| `extern func` | ✅ | runtime binding through `blow_register` |
| `native c { }` extraction | ✅ | `blow build` writes `<out>.native.c` |
| `--link` bridge | ✅ | compiles `<out>.native.so`, loaded by run/runner |
| Signature checks | 🟡 | compiler-based, mapped to `E0902`/`E0903` |
| Primitive/string/slice parameters | ✅ | slices carry an element kind |
| Slice/pointer returns | ✅ | numeric and fixed-layout class slices, ABI v4 |
| Arbitrary C containers/types | ❌ | not part of the ABI |

### Toolchain and quality

| Feature | Status | Notes |
|---|---|---|
| Lexer, parser, verifier | ✅ | split by grammar/role |
| AST arena and dumps | ✅ | `blow parse` |
| Bytecode and `.neb` | ✅ | deterministic, FNV-1a |
| Convolutions | ✅ | fold, propagate, DCE, jump threading |
| Function/method inlining | ✅ | small bodies |
| `blow` and `blow-runner` | ✅ | runner refuses `.x` |
| C embedding API | ✅ | `include/blow.h` |
| Freestanding core profile | ✅ | `include/blow_mcu.h`, static x86-64 |
| Cortex-M0+ / RP2040 image | 🟡 | compiles and links; not run on hardware yet |
| LM3S6965 QEMU image | ✅ | VM + UART executed under qemu-system-arm |
| Test suite + sanitizers | ✅ | 182 golden + 81 script checks, clean ASan/UBSan/Leak |

---

## Getting started

### Requirements

- A C11 compiler and `make`.
- A POSIX host for `thread`, channels and native sidecar loading.
- `cc` (or `BLOW_CC`) when using `blow build --link`.
- x86-64 Linux for the freestanding `blow-mcu-test` image.

There are no third-party libraries. The host build uses the system libc and
pthreads; the freestanding profile uses raw syscalls and a static arena.

### Build and test

```sh
make                    # blow + blow-runner
make test               # builds the test binaries, runs 263 checks (182 golden + 81 scripts)
make mcu-arm            # Cortex-M0+ flash image (needs arm-none-eabi-gcc)
make test-qemu          # run the LM3S6965 image under QEMU
make book               # build and serve the book on 127.0.0.1:9797
blow aot program.x out.c # experimental native C subset
blow aot --exe program.x app      # compile straight to a native binary
make test-asan          # the same suite with ASan + UBSan
```

The test target builds:

| Binary | Purpose |
|---|---|
| `blow` | full host toolchain |
| `blow-runner` | VM + `.neb` loader, no lexer/parser |
| `blow-embed-test` | C embedding and host-function checks |
| `blow-mcu-test` | freestanding static core-profile image |

### First program

```sh
./blow run examples/hello.x
./blow check examples/hello.x
./blow build examples/hello.x /tmp/hello.neb
./blow-runner run /tmp/hello.neb
```

```blow
func add(a: i64, b: i64): i64 = a + b

var total = 0
for i in 0..5 {
    total = total + add(i, i)
}
print("total:", total)
```

---

## Command-line tools

### `blow`

| Command | Description |
|---|---|
| `blow lex <file.x>` | token stream |
| `blow parse <file.x>` | AST dump |
| `blow check <file.x>` | parse + verify |
| `blow run <file.x\|file.neb>` | compile/load and execute |
| `blow build <file.x> [out.neb]` | compile to bytecode |
| `blow build --link <file.x> [out.neb]` | also build the native sidecar |

`blow build` writes a deterministic `.neb`. With `--link` and `native c`
blocks it also writes:

```
<out>.native.c          extracted C text
<out>.native.bridge.c   generated bridge (includes the native text)
<out>.native.so         shared object loaded next to the .neb
```

### `blow-runner`

```sh
blow-runner run <file.neb>
```

The runner contains only the VM and the bytecode loader. It refuses `.x`
source. It loads `<out>.native.so` when it exists next to the `.neb`.

### `blow-mcu-test`

```sh
blow-mcu-test <file.neb>
```

A freestanding static x86-64 image for the core profile. It reads the `.neb`
with raw syscalls and writes through a callback-backed sink.

### Environment variables

| Variable | Meaning | Default |
|---|---|---|
| `BLOW_QUANTUM` | task instructions per timeslice | `1000` |
| `BLOW_MAX_BYTES` | Gills limit for the VM heap | unlimited |
| `BLOW_MEM_TRACE` | print Gills statistics at exit | off |
| `BLOW_GC_TRACE` | print GC runs | off |
| `BLOW_TRACE` | print executed opcodes | off |
| `BLOW_OPT_TRACE` | print Convolutions counters | off |
| `BLOW_INLINE_TRACE` | print inlined functions | off |
| `BLOW_CC` | C compiler used by `--link` | `cc` |

---

## Execution model

```
 source .x
    │
    ▼
 lexer ──► parser ──► verifier ──► lowering ──► Convolutions
                                                      │
                                                      ▼
                                                 Program / .neb
                                                      │
                                                      ▼
                                            VM ──► result
```

| Stage | Responsibility |
|---|---|
| Lexer | tokens, strings, numbers, raw `native c` blocks |
| Parser | recursive descent, arena AST, diagnostics |
| Verifier | names, arity, types, interfaces, mutability, exhaustiveness |
| Lowering | stack bytecode, one chunk per function/method, inlining |
| Convolutions | constant folding/propagation, DCE, jump threading |
| VM | fixed frames, collections, classes, enums, GC, scheduler |

The `.neb` file is the only compiler artifact the device needs. A native
sidecar (`.native.so`) is optional and only required when the script calls
`extern` functions. The parser never sees untrusted source on the device.

---

## Profiles

| Profile | Entry point | Input | Runtime |
|---|---|---|---|
| Host toolchain | `blow` | `.x` or `.neb` | full VM, parser/compiler |
| Device runner | `blow-runner` | `.neb` | VM + loader, no parser |
| Embedded API | `blow.h` | source buffer | per-VM Gills heap |
| Core profile | `blow_mcu.h` | bytecode buffer | memory + sink |
| Freestanding image | `blow-mcu-test` | `.neb` file | no libc, no pthread |
| Native sidecar | `--link` | `.native.so` | loaded by run/runner |

The core profile is deliberately smaller:

- no pthread, tasks, threads, channels, `Shared` or atomics;
- no native C and no CLI;
- no file loader inside the VM (the startup code reads the `.neb`);
- a first-fit static arena, a tiny formatter and raw syscalls;
- features outside the profile fail with a runtime error, not a linker error.

The reference image targets x86-64 Linux. `ports/cortex-m0` adds an
RP2040/Cortex-M0+ image with its own linker script, startup, UART0 driver and
bytecode embedded in flash; it compiles and links, but hardware execution is
still pending. `ports/lm3s6965` adds a QEMU Cortex-M3 image that runs the VM
and UART under `qemu-system-arm`; `make test-qemu` checks the output.

---

## Language tour

### Values, classes and methods

```blow
class Counter {
    value: i64

    func bump() {
        self.value = self.value + 1
    }

    func get(): i64 = self.value
}

var c = Counter(value: 0)
c.bump()
c.bump()
print(c.get())          // 2
```

`val` makes the binding immutable; a class instance still has reference
semantics. Calling a mutating method through a `val` binding is rejected with
`E0207`.

### Enums and exhaustive `match`

```blow
enum Event {
    Tick(i64)
    Pin(i64)
    Fault
}

func describe(e: Event): string {
    match e {
        Tick(ms) { return "tick" }
        Pin(pin) { return "pin" }
        Fault    { return "fault" }
    }
    return "?"
}

print(describe(Event.Tick(4)))
```

If a variant is missing, the verifier reports `E0206`.

### Interfaces

```blow
interface Shape {
    func area(): i64
}

class Rect from Shape {
    w: i64
    h: i64

    func area(): i64 = self.w * self.h
}

val s: Shape = Rect(w: 2, h: 3)
print(s.area())         // 6
```

### Errors

```blow
func parse(n: i64): i64 {
    if n < 0 {
        throw "negative"
    }
    return n
}

try {
    print(parse(-1))
} catch e {
    print("caught:", e)
}
```

### Closures

```blow
func make(offset: i64): any {
    return func(x: i64): i64 {
        return x + offset
    }
}

val add10 = make(10)
print(add10(5))         // 15
```

Captures are copied by value; assigning to a captured local is rejected, and a
closure cannot capture across more than one lexical level. Closures do not
cross threads.

### Memory grants

```c
unsigned char buf[4] = {0};
BlowfishGrant g = { "uart0", buf, sizeof(buf),
                    BLOW_PERM_READ | BLOW_PERM_WRITE };
blow_grant(vm, &g);
```

```blow
val p = grant("uart0")
raw {
    p.write(65)
    p.offset(1).write(66)
    print(p.read(), p.offset(1).read())
}
```

Direct `read`/`write`/`ptr` outside `raw` is rejected with `E0210`. Grants can
be revoked; stale pointers are rejected by generation checks.

---

## Concurrency

X has two concurrency models, both explicit.

### Cooperative tasks

```blow
func sum_to(n: i64): i64 {
    var i = 0
    var total = 0
    while i < n {
        total = total + i
        i = i + 1
    }
    return total
}

val a = spawn sum_to(10)
val b = spawn sum_to(1000)

print(a.await(), b.await())
```

- `spawn` creates a deferred task; `await` runs it and caches the result.
- Tasks have their own VM stack and frames.
- A deterministic instruction quantum (`BLOW_QUANTUM`, default 1000) preempts
  a task; the scheduler is FIFO round-robin.
- `yield()` gives up the remaining timeslice.
- The main context is not preempted. Tasks run when the main context awaits or
  yields.
- `yield`/`await` under a `Shared.lock` callback are rejected; a lock callback
  is a non-preemptible critical section.

### POSIX threads

```blow
func count(c: Shared, n: i64): i64 {
    var i = 0
    while i < n {
        c.add(1)
        i = i + 1
    }
    return n
}

val counter = Shared(0)
val a = thread count(counter, 1000)
val b = thread count(counter, 1000)

a.join()
b.join()
print(counter.get())    // 2000
```

- Each `thread` gets an isolated VM and Gills heap.
- Arguments may be primitives, strings, channels, `Shared` and `atom`
  handles.
- `join()` returns a primitive or string result; globals are isolated.
- Channels carry primitives and strings with blocking `send`/`recv`; `close()`
  wakes waiters and lets receivers drain buffered values, then observe `nil`.
- `select(cases, [timeout_ms])` scans cases from a rotating offset and
  returns `[index, value]` (receive), `[index, nil]` (send or default), or
  `nil` on timeout/all-closed. A case is a channel or a map such as
  `{ch: c, send: v}`; `{default: true}` is taken when nothing is ready.
  It yields between passes, so it works with `spawn` tasks and OS threads.
- `Shared` deep-copies primitives, strings, lists, maps/classes and pointer/
  slice views. A view is a zero-copy buffer with its own lock, so writes are
  visible across threads and heaps; `s.lock(f)` holds the mutex while
  `f(current)` runs; the callback result is stored, or the mutated argument
  when it returns `nil`.
- `atom` provides `load`/`store` with explicit `relaxed`, `acquire`, `release`
  or `seqcst` ordering.

### Concurrency limits

- Channels are buffered (capacity ≥ 1); `close()` and `select` are supported.
- `Shared` map keys must be strings; cycles are rejected at depth 32.
- A `lock` callback parameter is an immutable binding; use `var y = x` to
  mutate fields of the copy.
- A blocked `send`/`recv` parks the OS thread, so do not share a channel
  between cooperative tasks on the same VM unless you know it cannot block.
- There is no channel cancellation; `select` timeouts cover the waiting case.
- Threads share one Gills budget, so the configured limit applies to the sum of
  all live thread heaps.
- `thread` is POSIX-only; the core profile excludes concurrency.

---

## Native C boundary

X does not embed a C compiler. It provides a narrow, explicit bridge.

### `extern func`

```blow
extern func add(a: i64, b: i64): i64

print(add(20, 22))
```

The call lowers to a host call by name. At run time the name resolves to:

1. a function registered with `blow_register`, or
2. an entry from a linked sidecar.

If neither exists, the VM reports a runtime error.

### `native c`

```blow
native c {
    #include <stdint.h>

    int64_t native_add(int64_t a, int64_t b) {
        return a + b;
    }
}

extern func native_add(a: i64, b: i64): i64

print(native_add(20, 22))
```

```sh
blow build --link native.x native.neb
blow run native.neb
```

`--link` generates a bridge from the `extern` declarations, includes the
native source in the same translation unit, and builds the shared object with
`cc`. Conflicting signatures fail with `E0903`; missing symbols fail with
`E0902`.

### ABI surface

| X type | Bridge type |
|---|---|
| `bool` | `bool` |
| `i8`…`i64`, `u8`…`u64`, `usize` | fixed-width C integers |
| `f32` / `f64` | `float` / `double` |
| `string` | `const char *` (NUL-terminated argument copy) |
| `slice T` / `ptr T` | `BlowSlice` (`data`, `len`, `perms`) |

Strings and slices are borrowed for the duration of the call. Returned strings
are copied into the VM heap. `slice T` and `ptr T` results are copied into
VM-owned storage during the call; numeric elements carry their kind and
fixed-layout class elements carry a field table, while `BlowSlice.len` stays a
byte count. The sidecar ABI version is 4, so older sidecars are rebuilt.

---

## AOT core (experimental)

`blow aot program.x out.c` emits a standalone C99 program for a small subset;
`blow aot --exe program.x app` compiles that C into a native executable with
the host `cc`, without the VM.

- `i8`…`i64`, `u8`…`u64`, `usize`, `f32`/`f64`, `bool`, `string`;
- string concatenation, `len`, `str(...)`, `==`/`!=` on strings;
- primitive/string lists: literals, indexing, `push`, `len`, `for x in xs`;
- classes with primitive/string fields, constructors, field access and methods;
- interfaces with primitive/string methods and tag-based dynamic dispatch;
- `try`/`catch`/`throw` with string exception values;
- maps with string/int/bool keys, an open-addressed index and one homogeneous value type;
- explicit `Map_<key>_<value>` types for parameters, returns and fields;
- function values and closures with up to 8 captures, nested closures and
  scalar/string/list/map/class/interface captures;
- mutex-protected arena allocation with pointer list/map handles and alias semantics;
- string-buffer fast path for alias-safe self-concatenation;
- `extern func` declarations and `native c` blocks;
- atomics with explicit load/store orderings;
- POSIX threads with typed arguments, result values and idempotent join;
- bounded channels with blocking send/recv, close and dynamic payloads;
- `Shared` cells with mutex-protected get/set/add/lock;
- synchronous tasks with `spawn`/`await` and cached results;
- receive-side `select` with timeout/default and an `AotSelect` result;
- simple enums and payload enums with one primitive/string payload, plus `match`;
- locals, assignment, arithmetic/comparison/bitwise operators;
- `if`/`else`, `while`, `for i in a..b`, `repeat … until`;
- `break`, `continue`, `return`;
- `match` on primitive literals, simple variants and payload variants, with `_`;
- named functions and recursion;
- `print(...)`.

The generated file is compiled with `cc` and does not contain the VM; `--exe`
runs that final compile step for you. Class
inheritance, non-integer collections, payload enums with class or multi-value
payloads, interface fields, function-valued class fields and unannotated
map/function boundary types are rejected with an AOT diagnostic. Generated strings, lists and maps allocate from an arena that
is destroyed at exit; there is no per-value free, so this path targets
short-lived native tools rather than long-lived services. Thirty-two native programs are compiled
and checked by the suite.

## Memory and Gills

Gills is the script-visible heap. Every block is tracked with its size, so the
VM can report usage, enforce a limit, and run the mark-and-sweep collector.

```sh
BLOW_MAX_BYTES=1048576 BLOW_MEM_TRACE=1 ./blow run app.neb
```

- `BLOW_MAX_BYTES` limits the tracked heap.
- `BLOW_MEM_TRACE=1` prints used/peak/blocks/limit at exit.
- Host grants are external memory: they are not part of the GC heap.
- `grant("name")` returns a byte pointer into a grant; pointers carry a
  grant id and generation, so revoked grants are rejected.
- `p + n`, `p.offset(n)` and `p.as_slice(n)` stay bounds-checked.
- `raw { }` is required for `read`, `write` and `ptr`.
- The gate is name-based in v0: user methods with those names also require
  `raw`.

The VM's own control structures (stacks, frames, queues) use the host
allocator. Gills tracks the script heap, not the interpreter itself.

---

## Bytecode and determinism

`.neb` is a compact, little-endian, padding-free container:

```
magic "BLOW" · version u16 · flags u16 · hash u32 · body
```

- Version: **15**.
- Hash: FNV-1a over the body.
- The same source and compiler produce the same bytes.
- `blow-runner` loads and executes without a lexer or parser.
- `blow run file.neb` and `blow-runner run file.neb` share the VM.
- No cryptographic signature yet; signing belongs to the embedded profile work.

`.neb` is not a stable public ABI yet. Version changes are expected while the
language is in v0.

---

## C embedding

`include/blow.h` is the minimal host API. Each `BlowfishVM` owns a Gills heap
and optional limits.

```c
#include <blow.h>

BlowfishVM *vm = blow_vm_new(&(BlowfishConfig){ .max_bytes = 1 << 20 });
BlowfishStatus st = blow_run_source(vm, src, len, "script.x");
if (st != BLOW_OK) {
    const BlowfishError *e = blow_last_error(vm);
    fprintf(stderr, "%s: %s\n", e->code, e->message);
}
blow_vm_free(vm);
```

### Host functions

```c
static BlowfishStatus add(const BlowfishValue *args, uint32_t argc,
                          BlowfishValue *result, void *user) {
    result->kind = BLOW_VAL_INT;
    result->as.i = args[0].as.i + args[1].as.i;
    return BLOW_OK;
}

blow_register(vm, "add", add, 2, NULL);
```

```blow
print(add(20, 22))   // 42
```

`BlowfishValue` carries `nil`, `bool`, `int`, `float`, `string` and `slice`.
String arguments are temporary NUL-terminated copies; slices are borrowed views
of granted memory. Returned strings are copied into the VM heap. Containers do
not cross the host boundary.

### Grants

```c
unsigned char buf[4] = {0};
BlowfishGrant g = { "uart0", buf, sizeof(buf),
                    BLOW_PERM_READ | BLOW_PERM_WRITE };
blow_grant(vm, &g);
```

### Core profile

```c
#include <blow_mcu.h>

static void sink(void *user, const char *data, size_t len) {
    /* UART, framebuffer, ring buffer... */
}

BlowMcuConfig cfg = { sink, NULL, 0 };
char err[128];
BlowMcuStatus st = blow_mcu_run(neb, len, &cfg, err, sizeof(err));
```

The core profile has no threads, channels, `Shared`, atomics, native code or
file loader. It is designed for hosts that own the bytecode buffer.

### Embedding limits

- Globals do not persist between `blow_run_source` calls.
- Only primitives, strings and slices cross the host boundary.
- Slice results are copied into VM-owned storage; a null pointer with a
  non-zero length, a length over 16 MiB, or a non-readable permission set
  fails the host call.
- Host function arity is checked; the VM accepts up to 16 arguments per call.
- The API is v0; structures may change between releases.

---

## Errors and diagnostics

Diagnostics carry a stable code, a source span and a message.

```
tests/lang/36-shared-class.x:9:14: error[E0207]:
cannot assign to field `value` of immutable binding `x`
```

| Code | Meaning |
|---|---|
| `E0102` / `E0103` | parser expected a token / statement boundary |
| `E0201` | undefined name |
| `E0202` | undefined function |
| `E0203` | type mismatch |
| `E0204` | wrong arity |
| `E0206` | non-exhaustive `match` |
| `E0207` | mutation through an immutable binding |
| `E0208` | unknown field |
| `E0209` | duplicate declaration |
| `E0210` | pointer access outside `raw` |
| `E0216` | value is not callable |
| `E0218` | method does not exist |
| `E0902` | unresolved native symbol |
| `E0903` | native signature mismatch |

Runtime failures (uncaught exceptions, revoked grants, unlinked externs) are
reported through the VM error sink. A Gills limit breach reports the required
and used bytes, then aborts the host process; it is not a recoverable VM
exception yet.

---

## Testing and quality gates

```sh
make test
make test-asan
```

The suite is split by concern:

| Suite | Checks |
|---|---|
| lexer | 7 |
| parser + parser errors | 20 |
| verifier + verifier errors | 40 |
| `tests/lang` programs | 62 |
| inlining | 9 |
| optimizations | 12 |
| `.neb` + runner | 4 |
| native C extraction + link | 23 |
| MCU core profile | 3 |
| Gills memory trace | 1 |
| C embedding | 1 |
| **Total golden** | **182** |

Twelve standalone scripts run as part of the same target and add 81
assertions: malformed `.neb` fixtures (16 files in both the VM and the runner),
native cwd/quoted-path/nil/libc/slice cases, MCU oversized-input/runtime-error
cases, and the thread-budget and closed-channel checks. They receive the same `BIN`, `RUNNER`, `MCU` and `ASAN` settings, keep
their stderr and exit status, and count a failure on timeout or a non-zero
exit. The harness prints the golden and script totals separately.

Quality gates for every change:

- clean build with `-Wall -Wextra -Werror`;
- new or edited source files stay at or below 200 lines;
- English comments and diagnostics;
- ASan + UBSan + LeakSanitizer clean;
- deterministic `.neb` (source and built bytecode produce the same output);
- new behavior has a test, or the README says it is not there.

The suite also verifies that native extraction/linking succeeds and fails for
the right reasons, the runner rejects source files, the freestanding MCU image
rejects excluded opcodes cleanly, and the negative scripts fail for the
documented reason instead of being accepted or timing out.

---

## Contributing

The project is intentionally small and strict. A change is ready when:

- it builds with `-Wall -Wextra -Werror`;
- new or edited source files stay at or below 200 lines;
- comments and diagnostics are in English;
- `make test` passes (263 checks: 182 golden + 81 scripts) and
  `make test-asan` is clean;
- new behavior has a golden test or a documented reason why it does not;
- `SPEC.md` and `STATUS.md` are updated when behavior or coverage changes.

There are no third-party dependencies. Do not add a build system, a package
manager or a runtime library without a design discussion first.

---

## Repository layout

```
include/          blow.h, blow_mcu.h
src/lexer/        tokens, scanner, numbers, strings, native blocks
src/ast/          arena AST, node kinds, dumps
src/parser/       recursive descent, split by grammar area
src/verify/       names, types, interfaces, mutability, returns
src/value/        runtime values
src/bytecode/     opcodes, chunks, .neb reader/writer
src/lower/        AST -> bytecode, inlining
src/opt/          Convolutions: fold, propagate, DCE, jump threading
src/gills/        size-tracked heap and grants
src/vm/           execution, GC, classes, enums, scheduler, threads
src/embed/        public C API, grants, host functions
src/cli/          lex, parse, check, run, build, aot, native linking
src/aot/          C99 backend: expressions, statements, lists, classes, enums
src/mcu/          freestanding runtime, allocator, formatter, startup
ports/            Cortex-M0+ and LM3S6965/QEMU board ports
tests/            lexer, parser, verify, lang, opt, inline, neb, native, mcu, aot
tests/suites/     the harness split by suite, sourced by tests/run.sh
examples/         small runnable programs
book/             the X book: a from-zero course, 26 chapters and references
scripts/          host-sync and repository helpers
```

---

## Limitations and non-goals

These are current limits, not hidden surprises.

### Language

- Classes have reference semantics, not value semantics.
- No inheritance.
- `wait until` compiles to a `yield` loop; it needs another runnable task (or
  an external change) to make progress.
- No generics or traits.
- No preprocessor, macros or `goto`.

### Runtime

- The `raw` gate is name-based, so user methods named `read`, `write` or
  `ptr` also require a `raw { }` block in v0.
- Host globals do not persist between `blow_run_source` calls.
- `@device` classes are views over a grant or a raw address. Field reads and
  writes become direct loads/stores at the field offset; nested device fields
  become sub-views. Construction requires `raw`:

  ```blow
  @device class Uart {
      dr: u32
      fr: u32
  }

  raw {
      val u = Uart(grant("uart0"))
      u.dr = 65
      while (u.fr & (1 << 5)) != 0 {}
  }
  ```

- pointer casts select an element width: `p as ptr u32`, `p as ptr u16`,
  `p as ptr u8`. `read`/`write` use that width and `p + n` advances by `n`
  elements. Byte pointers keep the old behaviour.
- `Shared` views are zero-copy and guarded by a per-buffer lock; a native call
  locks every shared view it receives for the duration of the call. A string
  slice cannot be shared.
- `Shared` map keys must be strings; cycles are rejected at depth 32.
- Channels are buffered primitives and strings; `close` and `select`
  (receive/send/default/timeout) are supported.
- `yield`/`await` inside a lock callback are rejected.
- The GC is stop-the-world on the host. The core/MCU profile disables it
  (`BLOW_NO_GC=1` on the host), so memory grows to the configured limit and
  then stops deterministically.
- Closures cannot cross thread boundaries.

### Native boundary

- Inline C is not executed directly; it is extracted and linked as a sidecar.
- Primitive, string and slice/pointer parameters are bridged, plus typed
  `slice T`/`ptr T` returns over numeric elements, `string`, or fixed-layout
  classes (sidecar ABI v4).
- A returned slice's `len` is bytes on the C side and elements on the Blow
  side. Class elements contain only fixed-width numeric/bool fields or nested
  fixed-layout classes in declaration order; list/map elements are not part of
  the C ABI.
- C signature checks rely on the C compiler; they are mapped to `E0902`/
  `E0903` but are not a semantic type checker.

### Platform

- `thread`, channels, `Shared` and `atom` are host features; the core profile
  excludes them.
- The reference freestanding image targets x86-64 Linux. The Cortex-M0+ port
  builds an RP2040 image but has not been exercised on a board; the LM3S6965
  QEMU port executes the same VM on emulated hardware.
- The port has no interrupt-driven UART, DMA or multicore support.
- No package manager, manifest or capabilities yet.
- No `.neb` signing or sandbox profile.

### Stability

- `.neb` v22 is not a stable ABI.
- The embedding API is v0 and may change.
- No compatibility promise before v1.0.

---

## Roadmap

1. **Value semantics for classes**, then layout intrinsics, pointer/enum
   casts and a representation layer for base enums.
2. **Real MCU port**: linker script, startup, UART, board hooks for the memory
   and output interfaces.
3. **Cubes**: manifest, dependencies, capabilities, `cube build/audit/size`.
4. **Native ABI**: return types beyond `u8` views, richer types, semantic
   signature
   manifests.
5. **Embedding hardening**: execution limits, JSON errors, stable error
   surface.
6. **Bytecode integrity**: signatures and bytecode capabilities for embedded
   profiles.

---

## Documentation

- [`SPEC.md`](./SPEC.md) — language specification, source of truth
- [`STATUS.md`](./STATUS.md) — delivered slices and current gaps
- [`REVIEW.md`](./REVIEW.md) — architecture, invariants, deviations, risks
- `TESTING.md` — local test log (uncommitted; ignored via `.gitignore`)
- [`BENCHMARKS.md`](./BENCHMARKS.md) — what is measured
- [`COMPARISON.md`](./COMPARISON.md) — design comparison
- [`PRACTICES.md`](./PRACTICES.md) — implementation practices

The README is an overview, not the specification. When they disagree,
`SPEC.md` and the tests win.

---

## Name and license

The name comes from the fish, not the cipher. The cipher was invented in 1993;
this language is from 2026 and does not need a KDF.

License: **TBD**, intended to be permissive. Until a license file is added,
treat the repository as all rights reserved.

---

**X v0** — small enough for a device, explicit enough for a serious
review.
