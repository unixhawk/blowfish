# X — status

Updated: 2026-12-14.

All checks run on the test host, via `scripts/sync.sh`. Nothing is compiled on
the local machine.

## Delivered slices

| Slice | Contents |
|---|---|
| 1 | lexer, tokens, harness |
| 2a | AST with arena, diagnostics, basic parser |
| 2b | classes, enum, interfaces, `match`, loops, `try` |
| 2c | `extern func` and `native c` in the AST |
| 3 | verifier: names, arity, duplicates, types |
| 4 | bytecode, lowering, VM: arithmetic, control, functions, collections, methods |
| 5 | classes: constructors, fields, methods, `self`, associated methods |
| 6 | enums (both forms) and `match` execution |
| 7 | mark-and-sweep GC on the host |
| 8 | `.neb`: build, loader, checksum, determinism |
| 9 | runner profile: VM + loader, without lexer/parser |
| 10 | interfaces, type inference, member verification |
| 11 | Convolutions: constant folding |
| 12 | propagation of inferred types into the symbol table |
| 13 | Convolutions: dead code elimination |
| 14 | payload type in patterns |
| 15 | Convolutions: jump threading |
| 16 | Convolutions: constant propagation |
| 17 | type of `self` in methods |
| 18 | return type inference |
| 19 | return type inference for methods |
| 20 | inlining for functions with expression bodies |
| 21 | fixpoint in return inference |
| 22 | binding mutability verification |
| 23 | inlining for functions with block bodies |
| 24 | field mutability on `val` receivers |
| 25 | inlining for methods through `self` |
| 26 | hardening: ASan/UBSan + review docs |
| 27 | `repeat … until`, `break`, `continue` |
| 28 | short-circuit `&&` / `||` |
| 29 | `try` / `catch` / `throw` at runtime |
| 30 | `str(...)` for all value kinds |
| 31 | string methods |
| 32 | list methods |
| 33 | bitwise operators |
| 34 | Gills v0: size-tracked heap, peak, limit |
| 35 | fixed-width integer range checks |
| 36 | minimal C embedding API |
| 37 | Gills v1: host grants + byte pointers |
| 38 | pointer arithmetic + slices |
| 39 | `raw { }` access control |
| 40 | host functions (`blow_register`) |
| 41 | `spawn` / `await` deferred tasks |
| 42 | `yield()` queue scheduler step |
| 43 | task suspension + interleaving |
| 44 | real `thread` + `join` |
| 45 | buffered channels (`channel`, `send`, `recv`) |
| 46 | `Shared` cell + `atom` load/store |
| 47 | closures + higher-order calls |
| 48 | `Shared.lock(func)` + named function values |
| 49 | instruction-quantum preemption |
| 50 | `extern func` host calls + `native c` parsing |
| 51 | `native c` extraction to `<out>.native.c` |
| 52 | `blow build --link` + sidecar `.so` loading |
| 53 | native signature/link verification by the C compiler |
| 54 | native failures mapped to `E0902`/`E0903` |
| 55 | `string` in the host and native ABI |
| 56 | `slice`/`ptr` in the host and native ABI |
| 57 | `Shared` deep copies for strings, lists and classes |
| 58 | lock callbacks are non-preemptible critical sections |
| 59 | portable MCU core profile (`blow_mcu.h`) |
| 60 | freestanding static MCU image (no libc) |
| 61 | Cortex-M0+ port: linker script, startup, UART0, embedded bytecode |
| 62 | channel `select` with send cases, default and timeout |
| 63 | zero-copy locked `Shared` views and fixed-layout aggregate slices |
| 64 | `size_of` / `align_of` / `offset_of` layout intrinsics |
| 65 | nested fixed-layout classes and `string` elements in native slices |
| 66 | `@device` classes: MMIO views, volatile field access, nested device views |
| 67 | typed pointers: element-width casts, read/write, scaled arithmetic |
| 68 | Cortex-M0+ IRQ dispatch: NVIC install/enable/disable |
| 69 | deterministic no-GC profile for core/MCU |
| 70 | LM3S6965 QEMU port: VM and UART executed on emulated Cortex-M3 |
| 71 | experimental AOT core: strings, lists, classes, enums, loops, match |
| 72 | AOT payload enums: primitive/string payloads, tagged C values, pattern binding |
| 73 | AOT interfaces: tagged value union, dynamic dispatch, interface params/returns |
| 74 | AOT exceptions: string throws, nested try frames, return/break/continue unwinding |
| 75 | AOT maps: string keys, primitive/string values, index/has/delete/keys/values |
| 76 | AOT function values: signatures, lambdas, captures, wrappers, invoke helpers |
| 77 | AOT arena, pointer list handles and volatile locals in try functions |
| 78 | AOT class locals in try functions and pointer map handles |
| 79 | AOT map iteration with key/value bindings |
| 80 | AOT FFI: extern prototypes, native C blocks and calls |
| 81 | AOT atoms: int/float/bool cells and explicit orderings |
| 82 | AOT threads: pthread wrapper, typed args/results, idempotent join |
| 83 | AOT channels: bounded FIFO, blocking send/recv, close, AotDyn payloads |
| 84 | AOT Shared: mutex cell, get/set/add, exception-safe lock callback |
| 85 | AOT tasks: spawn/await, cached result, no preemption |
| 86 | AOT map keys: string/int/bool keys, AotKey runtime, typed key lists/iteration |
| 87 | AOT explicit Map_* types for params, returns and class fields |
| 88 | AOT closures: 8 captures, nested closures, aggregate captures |
| 89 | AOT thread-safe arena and join-all at exit |
| 90 | AOT receive-side select with timeout/default and AotSelect |
| 91 | AOT map hash index: open-addressed slots, insertion-order arrays |
| 92 | AOT string-buffer optimization for alias-safe self-concatenation |

AOT runtime plan: [`docs/AOT-RUNTIME.md`](./docs/AOT-RUNTIME.md) — maps,
closures, concurrency, FFI and ownership for the C99 backend.

**Total: 182 golden checks + 81 standalone negative-script assertions, clean
build with `-Werror`. ASan/UBSan/LeakSanitizer clean.**

**Direction:** low-level core first. The language is meant to offer C-level
control (fixed-width integers, layout, pointers, `raw`, native C) plus optional
managed layers. Implemented so far: integers, bitwise ops, fixed-width range
checks, Gills heap accounting, host grants + byte pointers + arithmetic +
slices, `raw` context, small VM, managed layer. Still missing: layout
intrinsics, native ABI types, value semantics and hardware validation of the Cortex-M0+ port.

| Suite | Checks |
|---|---|
| lexer | 7 |
| parser + parser errors | 20 |
| verify + verify errors | 40 |
| `tests/lang` programs | 62 |
| inlining | 9 |
| optimizations | 12 |
| `.neb` + runner | 4 |
| native C extraction + link | 23 |
| MCU core profile | 3 |
| gills memory trace | 1 |
| C embedding | 1 |
| **Total** | **182** |

The suite is split into `tests/suites/*.sh`, sourced by `tests/run.sh`. Ten
standalone negative scripts run under the same driver with the same `BIN`,
`RUNNER`, `MCU` and `ASAN` settings: malformed `.neb` fixtures (16 files,
checked in both the VM and the runner), native cwd/quoted-path/nil/libc/slice
cases, the MCU oversized-input/runtime-error cases, and the thread-budget and
closed-channel checks. They add 60 assertions and their failures, timeouts and
stderr are kept.

## `src/` structure

| Folder | Role |
|---|---|
| `src/cli/` | commands: `lex`, `parse`, `check`, `run`, `build`, plus utilities |
| `src/embed/` | public C API: `blow_vm_new`, `blow_run_source`, errors |
| `src/gills/` | tracked heap: sizes, peak, limits |
| `src/lexer/` | tokens, scanner, keywords, numbers, strings, `native c` |
| `src/ast/` | arena, payloads, dump by category |
| `src/diag/` | diagnostics |
| `src/parser/` | recursive descent, split by grammar area |
| `src/verify/` | verifier, split by roles |
| `src/value/` | runtime values: nil, bool, int, float, string, lists, maps |
| `src/bytecode/` | opcodes, chunks, constant pool, `.neb` format |
| `src/lower/` | AST → bytecode |
| `src/opt/` | Convolutions: bytecode filters |
| `src/vm/` | stack execution, frames, calls |
| `src/mcu/` | portable core profile: memory bytecode + output sink |
| `src/main.c` | dispatch |

Rule: new or edited source files stay at or below 200 lines.

Full review: [`REVIEW.md`](./REVIEW.md) — pipeline, invariants, conscious
deviations from SPEC, risks and major remaining steps.

The folders for the next steps (`verify`, `lower`, `bytecode`, `vm`, `gills`)
exist; tasks, the scheduler, threads and the GC live inside `src/vm`.

## What the parser parses now

- `use` with `::` and alias;
- `val` / `var` / `const`, `func` with block body or expression body;
- `class` with `@repr(C)`, `@device`, `@volatile`, `@endian(big|little)`
  attributes, fields, methods and `from` interfaces;
- `interface` with signatures;
- `enum` in both forms (integer with a base and tagged union);
- `match` with wildcard, literal, identifier patterns and variant with
  sub-patterns;
- `if` / `else if` / `else`, `while`, `for … in`, `repeat … until`,
  `wait until`;
- `try` / `catch`, `throw` (as an expression), `return`, `break`, `continue`;
- `extern func` with parameters and return type; calls lower to host calls and
  resolve against `blow_register` at run time; `native c { }` blocks are
  extracted to `<out>.native.c`, and `blow build --link` builds and loads a
  `<out>.native.so` sidecar.
- expressions: literals, unary, binary with precedence, `as`, calls with named
  arguments, field access, indexing, lists, maps, ranges.

## What it does not parse yet

- `spawn` / `thread` as declarations (they work as unary operators).

## What `blow check` verifies

- defined names: variables, functions, classes, enums, interfaces, builtins;
- arity in calls to known functions;
- duplicate declarations in the same scope;
- types: primitives, classes, enums, interfaces; otherwise `E0217`;
- `self` is available in function bodies.

## What `blow run` runs

- values `nil`, `bool`, integers, `float`, `string`, lists, maps;
- global and local variables, simple and compound assignments;
- integer and float arithmetic, comparisons, `!`, `-`;
- bitwise `&`, `|`, `^`, `<<`, `>>`, `~`, including compound assignments;
- fixed-width ranges (`i8`…`i64`, `u8`…`u64`, `usize`) checked at
  initialization, assignment, parameters and returns; violations throw a
  catchable `E0304`-style error;
- `as` conversions between numeric types (`i8`…`i64`, `u8`…`u64`, `usize`,
  `f32`, `f64`), lowered to `OP_CAST`: int↔int is range-checked, int→float
  rounds for `f32`, and float→int truncates toward zero while rejecting
  NaN, infinities and out-of-range values; unsupported casts are rejected by
  the verifier with `E0203`;
- C embedding API: `blow_vm_new`, `blow_run_source`, `blow_last_error`, each VM
  with its own Gills heap and optional byte limit; host functions registered by
  name with `blow_register`, exchanging nil/bool/int/float/string/slice
  arguments and results; string arguments are temporary NUL-terminated copies,
  slices are bounded views of granted memory with permission bits, and returned
  strings are copied into the VM heap;
- `blow_mcu_run` loads `.neb` from memory and writes through a callback; the
  reference image is freestanding and static on x86-64 Linux with a first-fit
  allocator, a tiny formatter, raw syscalls and no libc; it excludes pthread,
  tasks, threads, channels, `Shared`, atomics and native code; `make mcu-arm`
  builds the RP2040/Cortex-M0+ variant with UART0 output and bytecode embedded
  in flash (see `ports/cortex-m0/README.md`);
- native results may be `slice T`/`ptr T` over numeric elements, `string`, or
  classes with fixed-width numeric/bool fields and nested fixed-layout classes;
  the VM copies the bytes and the element layout, so `len()`, `read(i)` and
  `write(i, obj)` use elements while the C side still sees a byte length;
- `extern func f(...)` calls a host function by name at run time; an unlinked
  symbol fails with a runtime error; `native c { ... }` blocks are extracted
  verbatim to `<out>.native.c`; `blow build --link` generates a bridge for
  primitive, `string` and slice/pointer parameter signatures, builds
  `<out>.native.so`, and `blow run` /
  `blow-runner` load it next to the `.neb`; the bridge includes the native
  source and links with `--no-undefined`, so mismatched signatures fail as
  `E0903` and missing symbols as `E0902`, with a Blow diagnostic pointing at
  the `extern` declaration;
- `spawn f(args)` creates a deferred task; `task.await()` runs it and caches
  the result; each task owns its own stack and frames; tasks are preempted after
  a deterministic instruction quantum (`BLOW_QUANTUM`, default 1000) and the
  scheduler is FIFO round-robin; `yield()` gives up the remaining timeslice;
  nested awaits work;
- `thread f(args)` starts a POSIX thread with its own VM and Gills heap;
  the heaps share one atomic budget, so `BLOW_MAX_BYTES` applies to their sum;
  `join()` returns a primitive or string result and reports a failed thread;
  thread globals are isolated;
- `channel(cap)` creates a buffered channel of primitives and strings;
  `ch.send(v)` blocks when full and `ch.recv()` blocks when empty; `ch.close()`
  wakes waiters, rejects further sends, and lets receivers drain the buffer
  before observing `nil`; `select(cases, [timeout])` accepts receive cases
  (a channel), send cases (`{ch: c, send: v}`), a `{default: true}` arm and an
  optional millisecond timeout; channels may be passed to threads, are owned by
  the creating VM, and are freed after threads join;
- `Shared(v)` is a mutex-protected cell with `get`, `set` and `add`; it
  deep-copies primitives, strings, lists and maps/classes into host memory;
  pointer/slice views become reference-counted zero-copy buffers with their own
  lock, so writes are visible across thread heaps; native calls lock the views
  they receive for the duration of the call; map keys must be strings and
  cycles are rejected at depth 32;
- `atom(v)` is a C11 atomic with `load`/`store` and explicit `relaxed`,
  `acquire`, `release`, `seqcst`; both can cross threads;
- `func(params) { ... }` creates a closure with by-value captures; function
  values can be stored, passed, returned and called (`OP_CALL_VALUE`); named
  functions can be used as values; assigning to a captured local and captures
  deeper than one level are rejected;
- `s.lock(f)` acquires the `Shared` mutex, calls `f(current)` under it, stores a
  primitive result of the same kind, and returns the new value; `nil` keeps the
  old value; locks are released on exception unwinding and before thread join;
  `yield`/`await` while holding a lock are rejected, and task preemption is
  suspended during a lock callback so same-VM tasks cannot deadlock on the
  mutex; multi-line lambdas work inside call arguments because braces
  re-enable newlines in the lexer;
- host grants: `blow_grant` / `blow_revoke`, language access via
  `grant("name")`, byte pointers with `read`, `write`, `offset`, pointer
  arithmetic (`p + n`), slices (`p.as_slice(n)`) with `len/read/write/ptr`,
  permission and bounds checks; pointer dereference requires `raw { }`
  (`E0210` outside);
- `wait until cond` compiles to `while !cond { yield() }`, so cooperative
  tasks make progress between checks;
- `size_of(T)`, `align_of(T)` and `offset_of(T, field)` are compile-time
  constants for fixed-layout classes and numeric types; they use the same
  field table as aggregate slices;
- `@device` classes are views over a grant or a raw address. `raw { Uart(addr) }`
  reads and writes fields directly at their offsets; every access is a
  volatile-style load/store, and nested device fields become sub-views;
- `p as ptr u32` changes the element width of a pointer; `read`/`write` and
  `p + n` then operate on whole elements;
- the LM3S6965 QEMU port runs the VM and UART on emulated Cortex-M3 hardware
  (`make test-qemu`);
- `blow aot file.x out.c` emits a standalone C99 program for primitive values,
  strings, integer lists, classes, simple enums, loops, `match`, functions and
  `print`; `blow aot --exe file.x app` builds it into a native binary with the
  host `cc`; neither path contains the VM;
- the core/MCU profile disables the collector; the host can opt in with
  `BLOW_NO_GC=1`, so memory grows to the Gills limit and then stops
  deterministically;
- the Cortex-M0+ port routes all peripheral IRQs through a generic dispatcher;
  C board code installs handlers with `board_irq_install` and toggles NVIC
  lines with `board_irq_enable`/`board_irq_disable`;
- string-keyed maps use an open-addressed index while keeping insertion order;
  non-string keys use the linear path;
- `&&` / `||` with short-circuit evaluation;
- `try` / `catch` / `throw`, including unwinding across frames and cleanup
  on `return`, `break` and `continue`;
- string concatenation;
- `if` / `else`, `while`, `repeat … until`, `for x in a..b`, `a..=b`,
  `for x in list`, `for k, v in map`, `break` and `continue`;
- indexing and writing `xs[i]`, `m[k] = v`;
- `len(...)` for lists, strings and maps;
- methods: `push`, `pop`, `len`, `has`, `delete`, `keys`, `values`, `clear`;
- `str(...)` for primitives, strings, lists, maps and enums;
- string methods: `trim`, `upper`, `lower`, `contains`, `starts_with`,
  `ends_with`, `split`, plus the existing `len`;
- list methods: `contains`, `index_of`, `join`, `reverse`, `first`, `last`;
- classes: constructors with named arguments `Point(x: 1, y: 2)`, fields
  read/written with `p.x`, methods with `self`, associated methods
  `Ring.empty()`;
- enums: variants without payload `State.Idle`, variants with payload
  `Event.Tick(1)`, explicit discriminants in the base form;
- `match` on enums: wildcard patterns `_`, literals, variants with
  nested sub-patterns (`Wrap(Num(n))`) and name binding; runtime checks use
  both the enum and variant identity, so two enums with the same variant name
  do not collide; `match` on an `any`/unknown-typed value accepts only `_` or
  literals;
- mark-and-sweep GC: roots = globals + stack, run only at safe points
  between instructions, initial threshold 1024 allocations; `BLOW_GC_TRACE=1`
  shows the cycles on stderr;
- `blow build file.x [file.neb]` produces serialized bytecode, and
  `blow run file.neb` loads it directly, without lexer/parser;
- `blow-runner run file.neb` — separate binary (`BLOW_PROFILE_RUNNER`) with
  VM and loader, without lexer, parser, verifier or lowering; it refuses `.x`
  source;
- interfaces: `class X from I` verified structurally (methods, arity, return),
  class → interface assignment, dispatch at runtime via `OP_INVOKE`;
- type inference for class/enum constructors, fields and methods; accessing a
  nonexistent field/method on a known type gives `E0208` / `E0218`;
- inferred types are kept in the symbol table: `val p = Point(...)` allows
  verifying `p.x` / `p.m()` without annotation; reassignment updates the
  inferred type, and annotated bindings verify the assignment;
- variant patterns bind the payload with the type declared in the enum:
  `A(p)` where `A(P)` makes `p.x` verifiable, and wrong arity gives `E0204`;
- `self` has the class type in method bodies, so `self.x` / `self.m()` are
  verified like any other access on the class;
- functions without a return annotation get the type inferred from the
  `return`s (or `nil` if they return nothing), so their calls are verified;
- the same for methods, with `self` typed: `b.make().get()` is verified end to
  end, including the fields on the result;
- inlining at lowering for functions with expression body or block body (up
  to 8 instructions): arguments are evaluated once into temporary locals,
  `return`s jump to the end of the inline region, with an anti-recursion guard
  and budget; `BLOW_INLINE_TRACE=1` shows the inlined functions;
- inlining for methods called via `self.method(...)`, using the current class;
  `self` remains the binding of the host method;
- return inference runs in fixpoint (up to 8 passes), so forward references
  between functions are resolved, and known types are not overwritten;
- `val` / `const` are immutable: assigning to them gives `E0207`; `var`,
  parameters and `self` are handled explicitly;
- fields of a `val` receiver are protected: `p.x = v` gives `E0207`, and
  calling a method that writes `self.<field>` on a `val` also gives `E0207`
  (effect analysis on the class methods, with cycle protection);
- Convolutions run at build: constant folding on integers, floats,
  comparisons, `!`, `-` and string concatenation; dead code elimination for
  blocks after `jump`/`return`/`halt`, branches with constant condition
  (`true`/`false`/folded bool), `push` + `pop` pairs and no-effect jumps;
  jump threading takes `jump`/`jump-if-false` directly to the final
  destination; constant propagation replaces `GET_LOCAL`/`GET_GLOBAL` with
  `CONST` within a basic block, with invalidation on jumps, calls and writes;
  `BLOW_OPT_TRACE=1` shows how many instructions were folded, propagated,
  eliminated and redirected;
- functions with parameters, calls, `return`;
- `print(...)`.

Example:

```neura
func add(a: i32, b: i32): i32 = a + b

var total = 0
for i in 0..5 {
    total = total + add(i, i)
}
print("total:", total)
```

## What does not run yet

- channel send-select, `default` arms and timeouts;
- list/map elements in native slices (no C layout);
- list/map elements in native slices (no C layout);
- nested, string and container elements in native slice types;
- on-hardware execution of the Cortex-M0+ image (it compiles, links and has a
  verified vector table, but the test host has no Pico or emulator);
- cryptographic signatures and embedded profiles for `.neb`.


## What is not verified yet

- pure recursion (without a base type) in return inference;
- inlining for methods called on a receiver other than `self`;
- inlining for bodies over 8 instructions;
- mutations through methods on container fields (`self.items.push(...)` is not
  reported as a field mutation);
- the `raw` / `unsafe` limits.

## Next step

1. Mutations through methods on container fields.
2. Inlining on receivers with known type (`p.m()`).
3. Gills: revocation inside a run and layout intrinsics.

v0 note: enums with a base are still represented as `V_ENUM`, not as raw
integers. Numeric `as` conversions exist, but the C layout of base enums is
still future work in the representation layer.

## How to run

```
bash scripts/sync.sh --build --test
bash scripts/sync.sh --build
```

With sanitizers, on the host:

```
make test-asan
```

Gills v0:

```
BLOW_MEM_TRACE=1 ./blow run file.x      # used/peak/blocks on exit
BLOW_MAX_BYTES=65536 ./blow run file.x  # hard heap limit
```

From C:

```c
BlowfishGrant g = { "uart0", buf, sizeof(buf),
                    BLOW_PERM_READ | BLOW_PERM_WRITE };
blow_grant(vm, &g);
```

```neura
val p = grant("uart0")
p.write(65)
p.offset(1).write(66)
```

On the host:

```
./blow run tests/lang/01-basic.x
./blow build tests/lang/01-basic.x /tmp/01.neb
./blow run /tmp/01.neb
./blow-runner run /tmp/01.neb
```
