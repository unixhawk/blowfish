# X — review guide (v0)

This document is for a full review of the current implementation: what exists,
what it guarantees, what is missing and where the risks are. The full
specification remains [`SPEC.md`](./SPEC.md); the slice-by-slice status is in
[`STATUS.md`](./STATUS.md).

## What can be run now

```sh
make                 # blow + blow-runner
make test            # 258 checks: 182 golden + 76 scripts
make test-asan       # the same tests with ASan + UBSan + LeakSanitizer

./blow run tests/lang/07-class.x
./blow build tests/neb/01-roundtrip.x /tmp/a.neb
./blow run /tmp/a.neb
./blow-runner run /tmp/a.neb
```

All commands run on the test host via `scripts/sync.sh`; nothing is compiled
locally.

## Pipeline

```
.x source
  → lexer
  → parser (AST in arena, indexed nodes)
  → verifier (names, types, interfaces, mutability, exhaustiveness)
  → lowering (bytecode + inlining)
  → Convolutions (fold, propagation, DCE, jump threading)
  → Program
      ├── directly into the VM (blow run source)
      └── serializes .neb → loader → VM (blow run / blow-runner)
```

## Module map

| Folder | Role |
|---|---|
| `src/lexer` | tokens, scanner, keywords, numbers, strings, `native c` |
| `src/ast` | node arena, payloads, dump |
| `src/parser` | recursive descent, split by grammar area |
| `src/verify` | scopes, types, inference, interfaces, mutability, `match` |
| `src/value` | runtime values: nil, bool, int, float, string, list, map, enum |
| `src/bytecode` | opcodes, chunks, constant pool, `.neb` |
| `src/lower` | AST → bytecode, including inlining |
| `src/opt` | Convolutions: bytecode filters |
| `src/vm` | execution, frames, collections, classes, enums, GC |
| `src/cli` | `lex`, `parse`, `check`, `run`, `build` |
| `include/blow.h` | public C surface: VM, config, run, last error |
| `src/embed` | embedding API: VMs, grants, host functions |
| `src/mcu` | portable core profile: memory bytecode, output sink, stubs |
| `src/gills` | tracked VM heap |

## Invariants

- **C11, zero dependencies**; clean build with `-Wall -Wextra -Werror`.
- **No source file over 200 lines**.
- **AST immutable after parsing**; nodes refer to each other via `NodeId`.
- **Deterministic bytecode**: fixed order, little-endian, no padding.
- **No hidden allocations in the VM**: all heap goes through `vm_alloc`.
- **GC only at safe points**, between instructions; never in `vm_alloc`.
- **Evaluation order** is left-to-right, top-to-bottom.

## Value and memory model

- Values: `nil`, `bool`, 64-bit integers, 64-bit `float`, immutable string,
  list, insertion-ordered map, enum with payload.
- Classes are represented as maps with a hidden `__class` marker; methods are
  resolved at runtime by `(class, name)`.
- Mark-and-sweep GC on the host: roots = globals + stack; threshold 1024, then
  `2 × live`. `BLOW_GC_TRACE=1` shows the cycles.
- Gills tracks every VM heap block with its size, peak and an optional
  `BLOW_MAX_BYTES` limit. Host grants add bounds-checked byte pointers,
  pointer arithmetic and slices with permissions and generation checks.
  Pointer dereference requires an explicit `raw { }` block (`E0210` outside);
  revocation inside a run and layout intrinsics are missing.

## Bytecode

- Stack machine, 32-bit operands, one chunk per function/method.
- Opcodes for arithmetic, control, collections, calls, classes, enums.
- `OP_INVOKE` dispatches by method name on the instance; no vtable.
- `OP_NEW` builds the instance from a map with fields in declaration order.
- `OP_TRY` / `OP_END_TRY` / `OP_THROW` use a VM handler stack; throwing
  unwinds frames to the nearest handler, restoring the saved stack pointer.

## Verification

- names, arity, duplicates, `bool` conditions;
- declared types + inference (bindings, fields, methods, returns, fixpoint);
- nominal interfaces with structural verification of methods;
- exhaustive `match` on enums;
- `val`/`const` mutability, fields and mutating methods on `val` receivers;
- `break` / `continue` only inside loops (`E0220`);
- fixed-width integer ranges (`u8`, `i32`, …) checked at assignment, parameter
  and return boundaries, with a catchable runtime error;
- `&&` / `||` operands must be `bool`, with short-circuit lowering;
- `try` / `catch` / `throw` bodies and the catch binding;
- `self` typed in method bodies.

Codes used: `E0201`–`E0218`, `E0400`, plus the lexer/parser ones.

## Optimizations (Convolutions)

| Filter | What it does |
|---|---|
| constant folding | folds `CONST CONST OP` and `CONST NEG/NOT` |
| propagation | `GET_LOCAL/GLOBAL` → `CONST` in a basic block, with invalidation |
| DCE | code after `jump`/`return`/`halt`, constant branches, `push`+`pop` |
| jump threading | jumps directly to the final destination of `jump` chains |

Inlining happens at lowering, not as a filter: functions with an expression
body or a block ≤ 8 instructions, plus methods called via `self`.

## Testing

- 182 golden checks and 76 script assertions: lexer, parser, parser errors, verify, verify errors,
  executable programs, inlining, optimizations, `.neb` roundtrip + determinism,
  runner, native C, the MCU image and the embedding host.
- Twelve standalone scripts add 60 assertions: malformed `.neb`
  fixtures, native cwd/quoted-path/nil/libc/slice cases, MCU input/runtime
  errors, the thread-budget check and the closed-channel send check.
  `tests/run.sh` runs them with the same `BIN`/`RUNNER`/`MCU`/`ASAN`
  environment and a timeout; stderr and exit codes are preserved.
- `as` casts, nested `match`, enum identity, channel strings/close/select (send/default/timeout), typed/aggregate native slices, zero-copy Shared views, thread
  failure reporting, the shared thread budget and `u8` slice returns each have
  tests in this total.
- Suite code lives in `tests/suites/*.sh`; `tests/run.sh` is only the driver
  and the shared helpers.
- `make test-asan` runs entirely with ASan + UBSan + LeakSanitizer; passed
  clean at the last check.
- The runner is tested separately: it accepts `.neb`, refuses `.x` source.

## Conscious deviations from SPEC (v0)

1. **Classes have reference semantics**, not value semantics. SPEC requires
   copying on assignment; v0 uses shared maps.
2. **Enums with a base are `V_ENUM`**, not raw integers; `as` casts lower to
   `OP_CAST`, but the C layout is still missing.
3. **Partial concurrency and a narrow native ABI**; `spawn`/`await`/`yield`
   implement preemptive tasks with per-task stacks, a deterministic instruction
   quantum (`BLOW_QUANTUM`, default 1000) and FIFO round-robin. `yield()` gives
   up the remaining timeslice. `thread f(args)` runs on a POSIX thread with its
   own VM and Gills heap; it accepts primitives, strings, channels, `Shared`
   and `atom` handles and returns primitives or strings, while globals remain
   isolated. `channel(cap)` carries
   buffered primitive and string values with blocking `send`/`recv`; a blocked
   call parks
   the OS thread, so cooperative tasks on the same VM should not share a
   channel. `Shared(v)` is a mutex-protected cell with `get`/`set`/`add`; it
   deep-copies primitives, strings, lists and maps/classes into host memory so
   another thread's heap never sees a foreign pointer; pointer and slice views
   become reference-counted zero-copy buffers with their own lock. `select`
   supports receive cases, send cases, a default arm and a timeout. Map keys must be
   strings and cycles are rejected at depth 32; a lock callback is a
   non-preemptible critical section, so tasks on the same VM cannot deadlock on
   the mutex. `atom(v)` is a C11 atomic with `load`/`store` and explicit
   orderings (`acqrel` is reserved for a future read-modify-write).
   `func(x) { ... }` creates a first-class closure; captures are copied by
   value, assignment to a captured local is rejected, and captures deeper than
   one lexical level are rejected. `Shared.lock(f)` runs `f(current)` under the
   mutex and stores a primitive result of the same kind; `yield`/`await` while
   holding a lock are rejected, and exceptions release locks during unwinding.
   `Shared` deep-copies classes and containers; pointer/slice views become
   reference-counted zero-copy buffers with their own lock, and native calls
   lock every shared view they receive. `extern func` resolves to a
   `blow_register` host function by name at run time; an unlinked symbol is a
   runtime error. `native c { ... }` blocks are extracted verbatim to
   `<out>.native.c`; `blow build --link` generates a bridge from primitive,
   `string` and slice/pointer parameter signatures and builds
   `<out>.native.so`, which `blow run` and
   `blow-runner` load next to the `.neb`. The bridge includes the native source
   in one translation unit and links with `--no-undefined`, so conflicting
   signatures fail as `E0903` and missing symbols as `E0902`. Only primitive,
   `string` and slice/pointer parameter types are bridged; `slice u8`/`ptr u8`
   results are copied during the call with their element width or field layout
   (sidecar ABI v4); numeric, `string` and fixed-layout class elements are
   accepted, list/map elements are not. `@device` classes map fields directly
   onto a grant or raw address; typed pointers select the element width for
   load/store and pointer arithmetic. The Cortex-M0+ port exposes a C-level
   IRQ install/enable API; the VM stays out of interrupt context. The
   LM3S6965 QEMU port executes the VM and UART end to end (`make test-qemu`);
   the RP2040 image is linked but still not run on a board. `blow aot` emits
   standalone C99 for primitives, strings, integer lists, classes, simple enums,
   loops, `match`, functions and `print`, without the VM; `--exe` invokes the
   host `cc` to produce a native binary.
   `blow_mcu.h` runs memory bytecode against an output sink; the
   reference image is freestanding and static on x86-64 Linux with a first-fit
   allocator, a tiny formatter and syscall I/O. It excludes pthread, tasks,
   channels, `Shared`, atomics and native code. `ports/cortex-m0` targets the
   RP2040/Cortex-M0+ with a linker script, startup, UART0 and embedded bytecode;
   it compiles and links, but has not been run on hardware.
   Host-grant
   byte pointers, arithmetic, slices, `raw` blocks and host functions work.
   The raw gate is name-based (`read`/`write`/`ptr`), so user methods with those
   names also require a `raw` block in v0. Host functions exchange primitives
   strings and slices; string arguments are temporary NUL-terminated copies,
   slices are bounded views of granted memory with permission bits, and
   returned strings are copied into the VM heap.
4. **Gills partial**: one size-tracked heap per VM, host grants with
   read/write/offset and revocation between runs; thread VMs get their own
   heaps but charge one shared atomic budget, and channels live outside them
   so send/recv can cross threads.
5. **`size_of`, `align_of` and `offset_of`** are folded to constants from the
   same field layout used by aggregate slices.
6. **Interfaces are nominal on assignment**, but dispatch is by name at
   runtime; no vtable.
7. **`.neb` v22** uses FNV-1a 32-bit, not BLAKE2s; no signature, no span table.
8. **Inlining has budget limits** (4 levels, 64 calls, body ≤ 8 instructions)
   and does not cover methods on other receivers.
9. **The GC is stop-the-world on the host**; the core/MCU profile disables it
   and relies on a bounded static heap. No write barriers, weak refs or
   finalizers.
10. **Maps keep insertion order**; string keys use an open-addressed index
   (expected `O(1)`), while non-string keys use the linear path.
11. **The CLI** is `blow ...`, not `cube ...`; cubes and manifests are still
    only in the documentation.

## Risks and technical debt

- The object model (map + hidden marker) is convenient, but does not yet offer
  value semantics; a change here touches the VM, `OP_NEW`, `OP_FIELD_*` and the
  GC.
- Inlining at lowering increases the number of local slots; there is no reuse
  or size limit per chunk.
- Mutation analysis is structural and conservative; it can miss mutations
  through containers or through indirectly called methods.
- Without a hash map, programs with large maps will be slow.
- `.neb` has no feature versioning or cryptographic integrity check yet.
- There is no cross-compiled runner or real MCU profile yet.

## Major remaining steps

1. **Gills**: host grants, pointer arithmetic, slices and `raw` blocks exist;
   next are revocation inside a run and layout intrinsics.
2. **Tasks and threads**: preemptive tasks, isolated threads, channels,
   `Shared`/atomics, closures and `Shared.lock` work; next are `Shared` of
   classes and `ref`.
3. **Object model with value semantics** for classes.
4. **Native C block linking** and the runner profile without libc.
5. **Cubes**: manifest, dependencies, capabilities, `cube build/audit/size`.
6. Host function registration, grants, execution limits and JSON errors on top
   of the minimal embedding API.
7. **Hash map** and collection optimizations.
8. **Spans in `.neb`** for runtime diagnostics.

## Where to look during review

- `src/vm/vm_run.c` — the execution loop and the stack contract.
- `src/lower/lower_inline*.c` — inlining and the `return` context.
- `src/opt/` — scanning, rebuild, fold, DCE, threading.
- `src/verify/verify_iface.c`, `verify_mut.c`, `verify_ret*.c` — the nontrivial
  semantic rules.
- `tests/` — each slice has an example and an expected file.
