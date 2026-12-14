# 9. The X language

X is a small systems language with optional managed layers. It is designed for
two environments that usually pull in opposite directions: a host application
where iteration speed matters, and a small device where every byte and every
dependency matters.

The source is compiled on the host. The device receives bytecode and a tiny VM,
or a native image produced by the AOT backend.

## 9.1 Design goals

1. **Compile once on the host, execute on the device.** The parser and compiler
   never run on the target.
2. **Deterministic by default.** No unspecified evaluation order. A
   single-threaded program produces the same output and the same `.neb` bytes.
3. **No hidden magic.** Explicit conversions, explicit memory access, explicit
   sharing between threads.
4. **Small, reviewable units.** Source files stay at or below 200 lines; each
   component has one job.
5. **Honest documentation.** Unimplemented features are listed as unimplemented,
   not implied.

## 9.2 Two execution paths

```
.x source
   │ parser + verifier
   ▼
bytecode .neb ──► VM (host, threads, channels, Shared, GC)
   │
   └──► C99 ──► cc ──► native binary (AOT, no VM)
```

The VM path is portable, instrumented and supports the full language. The AOT
path is native and currently covers a subset: primitive values, strings, lists,
classes, simple enums, loops, `match`, functions and `print`.

On MCU, bytecode is embedded in flash and runs freestanding.

## 9.3 The historical names

The compiler executable is still `blow`, bytecode files end in `.neb`, and the C
API uses `blow_`/`BLOW_`. The language and project are X. Renaming the CLI and
ABI is a separate migration; the book uses X for the language and mentions the
historical names where they appear in commands and code.

## 9.4 What X is not

- Not a scripting language bolted onto C; the VM is the execution model.
- Not a native compiler yet for the whole language; AOT is a subset.
- Not Rust: no borrow checker, no lifetime annotations.
- Not a formally verified language; it has runtime checks, not proofs.
- Not production-ready; it is a v0.1 MVP with a verified test suite.

## 9.5 The shape of a program

```x
class Point {
    x: i64
    y: i64
}

func distance_squared(a: Point, b: Point): i64 {
    val dx = a.x - b.x
    val dy = a.y - b.y
    return dx * dx + dy * dy
}

val p = Point(x: 3, y: 4)
print("distance squared:", distance_squared(p, Point(x: 0, y: 0)))
```

A program is a sequence of declarations and top-level statements. Functions,
classes, enums, interfaces and extern declarations are declarations. Top-level
statements run in order.

## 9.6 Values

X values include:

- `nil`, `bool`, `i8`…`i64`, `u8`…`u64`, `usize`, `f32`, `f64`;
- `string`, `list`, `map`;
- classes (reference semantics);
- enums (simple or payload);
- pointers, slices, grants;
- `channel`, `Shared`, `atom`;
- `Task`, `Thread`;
- closures.

The VM represents them with a tagged union. The verifier tracks static types
where possible; `any` is the dynamic escape.

## 9.7 Memory model in one page

- **Gills** tracks every VM heap allocation and its size.
- **GC** is mark-and-sweep on the host; roots include globals, stack, frames,
  tasks and locks.
- **No-GC** is available for deterministic core/MCU code.
- **Grants** are external memory with permissions and generations.
- **Pointers** reference a grant, an offset and a generation.
- **Slices** are views over a grant with an element kind.
- **`raw`** gates pointer and device access.
- **`@device`** maps fields onto a grant or a raw address.

The language does not hide the heap, but it does not force manual `malloc` for
ordinary script values.

## 9.8 Concurrency in one page

- `spawn` creates a cooperative task; `await` runs it and caches the result.
- `yield()` gives up the timeslice.
- `thread` starts an OS thread with its own VM and heap.
- `channel(cap)` sends values; `close` drains; `select` waits on many.
- `Shared` is a mutex-protected cell; pointer/slice views are zero-copy with a
  per-buffer lock.
- `atom` provides explicit atomic orderings.

Tasks share one VM; threads do not. Values cross threads by copy, channel or
`Shared`.

## 9.9 Error handling

- `throw` and `try`/`catch` for script-level errors.
- Fixed-width range errors are catchable runtime errors.
- VM faults (bad bytecode, type mismatch) terminate the run with a diagnostic.
- AOT rejects exceptions for now; the limitation is documented, not hidden.

## 9.10 The test suite

The suite is part of the language definition:

- lexer, parser, verifier and negative diagnostics;
- executable programs;
- bytecode round-trip and determinism;
- native sidecars;
- MCU profile and QEMU execution;
- AOT native programs;
- ASan/UBSan/LeakSanitizer runs.

A feature without a test is a claim, not a feature.

## 9.11 What to remember

- X compiles to bytecode and, for a subset, to C99.
- The VM runs on host and MCU; AOT removes the VM.
- Values are tagged; classes are references; strings are immutable.
- Gills + GC manage the heap; grants manage external memory.
- Tasks and threads are different concurrency models.
- Historical `blow`/`.neb` names remain.
- The test suite is the contract.

Next: [X syntax and semantics](10-x-syntax.md).
