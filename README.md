# Blowfish 🐡

**A low-level systems language with high-level reach, built for embedded.**

`C11` · host-compiled · tiny device VM · deterministic · zero dependencies

---

> Blowfish is not the Blowfish cipher. Blowfish is the fish that looks harmless
> until you ship it to production.

## What it is, in 30 seconds

Blowfish is a low-level language for host applications and microcontrollers:
fixed-width integers, explicit layout, pointers and raw memory are the core.
On top of that, optional managed layers add GC, dynamic collections, classes
and exceptions for application code.

Source code is compiled on the host into `.neb` bytecode; the device runs only
a small VM — no lexer, no parser, no surprises. Profiles decide what is
allowed: an MCU build can drop GC, floats and dynamic allocation; a host build
can keep everything.

The syntax sits at the intersection of systems control and scripting
ergonomics: fixed-width integers and explicit layout, immutability by default,
explicit conversions, exhaustive `match`, clean surfaces, and
insertion-ordered maps. The result is a language that looks like an adult,
compiles like a compiler, and runs like firmware.

## Everything, in layers

“Everything” does not mean one giant runtime. It means one language with
layers that can be enabled or disabled by profile:

| Layer | What it gives you | Status |
|---|---|---|
| **Low-level core** | fixed-width integers, bitwise ops, layout, pointers, `raw`, native C | partial: integers, bitwise, range checks, Gills heap + grants, pointer arithmetic, slices and `raw { }` access control done; layout/native next |
| **Managed layer** | GC, lists/maps, strings, classes, enums, exceptions | done on host |
| **Toolchain** | verifier, optimizer, `.neb`, separate runner | done |

The low-level core is the active milestone. The managed layer is already real
and tested; it is not a substitute for C-level control, and the README does not
pretend otherwise.

## What already works

This is not a mockup. It is a working MVP with **106 automated checks**.

| Area | Status |
|---|---|
| lexer, parser, arena AST | ✅ |
| name, arity, type, duplicate checks | ✅ |
| classes, fields, methods, `self` | ✅ |
| payload enums + exhaustive `match` | ✅ |
| interfaces + dispatch | ✅ |
| `try` / `catch` / `throw` runtime | ✅ |
| `str(...)` for every value kind | ✅ |
| string methods (`trim`, `split`, …) | ✅ |
| list methods (`contains`, `join`, …) | ✅ |
| bitwise `& | ^ << >> ~` + compound forms | ✅ |
| fixed-width integer ranges (`u8`…`i64`) | ✅ |
| C embedding API (`blow.h`) | ✅ minimal |
| MCU core profile (`blow_mcu.h`) | ✅ static, no libc (x86-64) |
| host functions (`blow_register`) | ✅ primitives, string, slice |
| `spawn` / `await` tasks | ✅ deferred, cached result |
| task preemption + `yield()` timeslice | ✅ quantum, FIFO |
| `thread` + `join` | ✅ isolated VM/Gills, primitives |
| `extern func` → host function | ✅ bound by name at run time |
| `native c { }` blocks | ✅ extracted, linked, signature-checked |
| `channel(cap)` + `send`/`recv` | ✅ buffered, blocking |
| `Shared` cell (`get`/`set`/`add`/`lock`) | ✅ mutex, deep copies |
| `atom` load/store + orderings | ✅ C11 atomics |
| `func(...)` closures + captures | ✅ by value, higher-order |
| host grants + byte pointer `read`/`write`/`offset` | ✅ v0 |
| pointer arithmetic + slices (`p + n`, `p.as_slice(n)`) | ✅ v0 |
| `raw { }` access control for pointer dereference | ✅ v0 |
| lists, maps, collection methods | ✅ |
| mark-and-sweep GC on host | ✅ |
| Convolutions: folding, propagation, DCE, jump threading | ✅ |
| function + method inlining | ✅ |
| deterministic `.neb` + checksum | ✅ |
| standalone runner, no lexer/parser | ✅ |
| ASan + UBSan + LeakSanitizer | ✅ clean |

What it still dreams about: `Shared` of classes, native C linking, and a real
MCU profile. Those are on the roadmap,
not smuggled into the README as if they already existed.

## A taste of the language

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

No semicolons. No `impl`. No inheritance. No “oops, forgot `mut`”. The compiler
is friendly, but it is not naive.

```blow
enum Event {
    Tick(u32)
    PinChange(u8, bool)
    Fault(u16)
}

func handle(e: Event) {
    match e {
        Tick(ms)        { print("tick", ms) }
        PinChange(p, h) { print("pin", p, h) }
        Fault(code)     { print("fault", code) }
    }
}
```

`match` is exhaustive. If you forget a variant, you do not reach production —
you reach `E0206`, which is much cheaper.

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

Nominal interfaces, structural verification, runtime dispatch. No hidden
vtables, no magic.

## Quick start

All you need is a C11 compiler and `make`. That is the whole dependency graph.

```sh
make                    # blow + blow-runner
make test               # 106 checks
make test-asan          # same tests, with sanitizers

./blow run examples/hello.x
./blow build examples/hello.x /tmp/hello.neb
./blow-runner run /tmp/hello.neb
```

The two binaries are intentionally different:

| Binary | Contains | Use it for |
|---|---|---|
| `blow` | lexer, parser, verifier, lowering, optimizer, VM | host development |
| `blow-runner` | only the VM + `.neb` loader | the device |

The runner refuses `.x` source. If you want to compile on the device, get a
bigger MCU or a smaller language.

## Embedding

The VM can be hosted from C. Each VM owns its own Gills heap, so two VMs in the
same process cannot corrupt each other:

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

Host memory is granted explicitly and reached through byte pointers:

```c
unsigned char buf[4] = {0};
BlowfishGrant g = { "uart0", buf, sizeof(buf),
                    BLOW_PERM_READ | BLOW_PERM_WRITE };
blow_grant(vm, &g);
```

```neura
val p = grant("uart0")
p.write(65)
p.offset(1).write(66)
print(p.read(), p.offset(1).read())
```

Host functions are registered by name and called from scripts:

```c
static BlowfishStatus add(const BlowfishValue *args, uint32_t argc,
                          BlowfishValue *result, void *user) {
    result->kind = BLOW_VAL_INT;
    result->as.i = args[0].as.i + args[1].as.i;
    return BLOW_OK;
}

blow_register(vm, "add", add, 2, NULL);
```

```neura
print(add(20, 22))   // 42
```

For small targets, `blow_mcu.h` runs bytecode from a memory buffer and writes
through a callback. The included reference image is **freestanding and static
on x86-64 Linux**: no libc, no pthread, no CLI, no file loader inside the VM;
it carries a first-fit static allocator, a tiny formatter and raw `read`/`write`
syscalls. Bytecode is still loaded from a file by the tiny startup code, and
the target is Linux rather than a real MCU.

v0 host functions exchange `nil`, `bool`, `int`, `float`, `string` and slices.
String arguments are NUL-terminated copies borrowed for the call; slices are
borrowed views of granted memory with read/write permission bits. Returned
strings are copied into the VM heap; slice returns are not supported yet.
Containers stay inside the VM. Globals do not persist between calls yet;
layout intrinsics and a freestanding MCU profile are next.

## How a program flows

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

- The **verifier** catches missing names, wrong arities, incompatible types,
  unimplemented interfaces, incomplete `match`, and mutations through `val`.
- **Lowering** produces stack bytecode, one chunk per function/method.
- **Convolutions** folds constants, propagates values, removes dead code, and
  redirects jumps.
- The **VM** has fixed-size frames, collections, classes, enums, and a simple GC.

## Design principles

1. **Deterministic by default.** No “it depends on the compiler” evaluation order.
2. **Compile on host, execute on device.** The parser attack surface never
   reaches the MCU.
3. **No hidden allocations.** Every heap allocation goes through the same gate.
4. **Stable error codes.** `E0207` does not change because we got bored.
5. **No source file over 200 lines.** It is not a style rule; it is a review
   survival strategy.
6. **Measure before optimizing.** Then measure again. Then run sanitizers.

## Why “Blowfish”?

Because it is small, looks funny, and has teeth. Exactly like a language that
has to run on a microcontroller without dragging a 40 MB runtime behind it.

The name comes from the fish, not the cipher. The cipher was invented in 1993;
this language is from 2026 and still does not need a KDF.

## Repository layout

```
src/lexer/     tokens, scanner
src/ast/       node arena + dump
src/parser/    recursive descent
src/verify/    types, interfaces, mutability, returns
src/value/     runtime values
src/bytecode/  opcodes, chunks, `.neb`
src/lower/     AST -> bytecode + inlining
src/opt/       Convolutions
src/vm/        execution, GC, collections, classes, enums
src/cli/       lex, parse, check, run, build
tests/         lexer, parser, verify, lang, opt, inline, neb
```

## Status

- **v0 / MVP**: functional, tested, still before the first MCU profile.
- Classes currently have reference semantics; value semantics are on the list.
- `spawn` defers a named function until `await`; repeated `await` returns the
  cached result. Each task has its own VM stack and frames. A deterministic
  instruction quantum (1000 by default, `BLOW_QUANTUM`) preempts running tasks,
  and `yield()` gives up the rest of the timeslice; the scheduler is FIFO
  round-robin. `thread f(args)` runs on a real POSIX thread with its own VM and
  Gills heap; arguments and results are primitives and globals are isolated.
  `channel(cap)` gives threads a buffered channel of primitives with blocking
  `send`/`recv`. `Shared(v)` is a mutex-protected cell (`get`/`set`/`add`) that
  deep-copies primitives, strings, lists and maps/classes across threads, and
  `atom(v)` is a C11 atomic (`load`/`store` with explicit `relaxed`, `acquire`,
  `release`, `seqcst`). `extern func f(...)`
  declares a C symbol resolved against `blow_register` at run time; a missing
  symbol is a runtime error. `native c { ... }` blocks are extracted verbatim
  to `<out>.native.c`; `blow build --link` generates a C bridge from the
  `extern` declarations (primitives, `string`, and `slice`/`ptr` parameters),
  builds `<out>.native.so` with `cc`, and both `blow run` and `blow-runner`
  load that sidecar next to the `.neb`. The bridge includes
  the native source, so mismatched signatures fail with `E0903` and missing
  symbols with `E0902`; `--no-undefined` keeps the sidecar honest. `func(x) {
  ... }` creates a first-class closure; captures are copied by value, calls go
  through
  `OP_CALL_VALUE`, and nested captures more than one level deep are rejected.
  `s.lock(f)` holds the mutex while `f(current)` runs, stores a primitive
  result of the same type back, and returns the new value (a `nil` result keeps
  the old value). Named functions can be used as values. `Shared` values are
  deep-copied in and out, so a class instance can live there; map keys must be
  strings, cycles are rejected at depth 32, and mutating a `lock` argument
  needs a local `var` because callback parameters are immutable bindings. A
  `lock` callback is a non-preemptible critical section (yield/await are also
  rejected), so another task cannot deadlock on the same mutex. Gills tracks
  every heap block with its size,
  peak and optional limit; host grants expose bounds-checked byte pointers,
  arithmetic and slices, and pointer dereference requires an explicit
  `raw { }` block (`E0210` otherwise).
- `.neb` v14 uses FNV-1a; cryptographic signing arrives with the embedded profile.

Honest details, no marketing: [`REVIEW.md`](./REVIEW.md) and
[`STATUS.md`](./STATUS.md).

## Documentation

- [`SPEC.md`](./SPEC.md) — the full specification, source of truth
- [`REVIEW.md`](./REVIEW.md) — review guide: architecture, invariants, deviations
- [`STATUS.md`](./STATUS.md) — what is delivered and what comes next
- [`BENCHMARKS.md`](./BENCHMARKS.md) — what we measure
- [`COMPARISON.md`](./COMPARISON.md) — against Rust, Zig, Go
- [`PRACTICES.md`](./PRACTICES.md) — implementation practices

## Roadmap

1. Gills: grants, arithmetic, slices and `raw` blocks exist; next are
   revocation inside a run, layout intrinsics, and per-thread heaps.
2. A real MCU profile: linker script, startup, UART and a board port of the
   memory/logging hooks.
3. Value-semantics object model for classes.
4. Cubes: manifest, dependencies, capabilities, `cube build/audit/size`.
5. Execution limits and JSON errors on top of the minimal embedding API.

## License

TBD. Probably something permissive. The fish agrees.

---

**Blowfish v0** — small enough for an MCU, stubborn enough for a serious review.
