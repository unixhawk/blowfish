# Blowfish — Specification

Version: `0.1.0-draft`
Status: design + v0 MVP (see STATUS.md for what runs today)
Author: Paul + assistant
Source of truth for the language, runtime, and embedding API.

Conventions for reading the document:

- **✅ DECIDED** — closed, implemented as such.
- **🟡 PROPOSED** — argued and recommended, but not yet explicitly confirmed.
- **⏸ DEFERRED** — consciously left for a future version.

---

## 1. Scope and non-scope

### 1.1 Scope

Blowfish is an **embedded** scripting language: it runs inside a host
process written in C, which explicitly injects all its capabilities
(I/O, time, hardware). The host decides what the script can do; the script has no
implicit access to anything.

Goals, in order:

1. **Embeddable** — one public header, one static library, zero dependencies.
2. **Low-level** — controllable layout, fixed widths, register access.
3. **Deterministic by default** — code without `thread` produces the same output
   for the same input. Real parallelism (`thread`) is opt-in and explicitly gives
   up this guarantee.
4. **Generatable** — unambiguous grammar, a single canonical form per
   construct, structured diagnostics.

### 1.2 Non-scope (v0.1)

- Inheritance between types, implicit vtables.
- Asynchronous OS-level preemption. Task scheduling uses a deterministic
  instruction quantum; `thread` is opt-in and uses exclusively `Shared`,
  `atom`, and channels (§4.8).
- Shared memory between tasks by default: none.
- Preprocessor, macros, `goto`.
- Access to memory outside regions explicitly granted by the host.
- Fabricating pointers from integers (numeric addresses).
- Generics, traits, pattern matching on arbitrary values.
- Network, filesystem, processes — all come from the host, as injected functions.
- Syntactic compatibility with any existing language.

---

## 2. Lineage

Basic rule: **each layer has a single authoritative parent.** When two
parents want the same layer, one loses. The combination works only through
separation of responsibilities.

| Layer | Parent | We take | We explicitly refuse |
|---|---|---|---|
| Execution model | **C** | explicit, no magic, fixed evaluation order | manual pointers, UB, preprocessor, platform-dependent `int` |
| Backend | **own** | compact bytecode, small VM, host-side compilation | native codegen, JIT, self-modifying code |
| Concurrency | **Go** | `spawn` tasks with a deterministic quantum | shared memory by default, implicit locking |
| Memory | **C** | allocation through an injectable allocator, values on stack/arena | `malloc` visible from the script |
| Discipline | **Rust** | immutable by default, explicit conversions, exhaustive `match`, checked overflow | borrow checker, lifetimes, traits, generics (v0.1) |
| Syntactic surface | **Go** | few constructs, a single canonical form, mandatory formatter | zero values, `error` as a secondary return, `nil` interface |
| Embedded script | **PHP** | the script lives in the host, injected context, insertion-ordered map | `$`, loose `==`, auto-vivification, implicit global variables, silent errors |
| Errors in the script | **PHP** | `try`/`catch`, stack trace with span | error suppression, `@` |
| Errors at the FFI boundary | **Rust → C ABI** | status codes + out-params | unwinding through C |
| Strings | **C + PHP** | immutable bytes, length-prefixed, first-class | implicit encoding, NUL-terminated strings as semantics |

### 2.1 Why PHP is relevant, not ridiculous

PHP was designed as a scripting language **embeddable in a host process**
(the web server). That is exactly the problem Blowfish solves, with a different
host. From PHP we take the integration model and the ordered maps; we refuse
the loosely-typed model.

### 2.2 Anti-features (deliberately refused)

These are things the language will **never** have, not merely
"not yet":

- Implicit conversions between types.
- Truthiness (`if 0`, `if ""`, `if []`).
- Auto-vivification of data structures.
- Implicit global variables.
- Unspecified evaluation order.
- Undefined behavior in code written in Blowfish. The only declared exception
  is `native`, where C can do anything.
- Errors that return `nil` instead of signaling.

---

## 3. Build profiles

✅ **DECIDED** — both profiles, with the MCU as the reference.

### 3.1 `BLOW_PROFILE_MCU` (reference)

- No libc in the core: no `malloc`, no `stdio`, no `format`.
- Arena from a fixed buffer provided by the host.
- No heap allocated by the runtime.
- Float optional, fully compiled out of the build with `BLOW_NO_FLOAT`.
- Error messages = code + span, without string formatting.
- The source arrives as a buffer from the host; no file loader.
- Mandatory limits: steps, bytes, depth.
- `map` with a maximum capacity fixed at compile time.

### 3.2 `BLOW_PROFILE_HOST`

- Arena allocated through `alloc`/`dealloc` from `BlowfishConfig`.
- Full float (`f32`, `f64`), message formatting.
- File loader and REPL.
- Dynamic `map`.
- Generous default limits, but present.

### 3.3 Golden rule

Any functionality that cannot be expressed in the MCU profile must either be
removed or explicitly marked as available only in the HOST profile. There is
no "separate version" of the language.

---

## 4. Execution and compilation model

✅ **DECIDED** — compilation to bytecode on the host, execution on the VM.

Decision 003 (tree-walking) is **replaced** by decision 021. The parser and the
AST remain necessary; only the backend changes.

### 4.1 Pipeline

```
source .x
   │ lexer
   ▼
tokens
   │ parser
   ▼
AST
   │ verification
   ▼
verified AST
   │ lowering
   ▼
bytecode
   │ L1 optimization
   ▼
final bytecode .neb
   │ serialization
   ▼
══════════ build / run boundary ══════════
   │ loading + integrity verification
   ▼
VM → execution
```

### 4.2 Two artifacts, two binaries

| Tool | What it contains | Where it runs |
|---|---|---|
| `cube build` / `blow build` | lexer, parser, verification, lowering, optimizer | host, at development time |
| `blow-runner run` | VM + bytecode loader; **no lexer and parser** | device |

The runner build is compiled with `BLOW_PROFILE_RUNNER`; in v0 the target is
`make blow-runner`, and the binary accepts only `.neb`. On an MCU this
saves flash and completely eliminates the attack surface of parsing source at
runtime.

### 4.3 Stages

1. **Lexer** — tokens with span.
2. **Parser** — AST. On the first syntax error it reports and stops.
3. **Verification** — a separate pass, before any execution:
   declared types, defined variables and functions, arity, mutability,
   `match` exhaustiveness, `raw` limits, bounds proofs for pointers,
   computation of the maximum stack per function.
4. **Lowering** — AST → bytecode; each function becomes a chunk with a
   fixed-size frame, known at build time.
5. **L1 optimization** — constant folding, dead code elimination, jump
   threading. See `BENCHMARKS.md` §7.
6. **Serialization** — `.neb` format, deterministic, byte for byte.

### 4.4 Bytecode format

- **Stack machine.** Frames have a fixed size, computed at build time;
  the frame stack is preallocated at `max_depth`. No dynamic growth.
- **Variable-length instructions**: 1 byte opcode + varint operands.
  Constants are indexed in a per-chunk pool.
- **Typed opcodes** (`i32_add`, `f64_mul`, `str_concat`, `u8_load_vol`)
  plus a generic fallback (`add_any`) for cases without type facts.
- **Handler table** for `try`/`catch`, with instruction ranges.
- **Spans** in a side table, delta-encoded. They can be removed at
  build time (`--strip-debug`) keeping only the function span.
- **Immutable at runtime.** No self-modification, no W^X. For embedded,
  this means the bytecode can sit directly in flash.
- **Integrity**: hash at build time, optional signature, verification at load time.

`.neb` header v20, implemented now (little-endian, no padding):

| Field | Bytes | Meaning |
|---|---|---|
| magic | 4 | `BLOW` |
| version | 2 | `20` |
| flags | 2 | `0` in v20 |
| hash | 4 | FNV-1a over the body |
| main_chunk | 4 | the index of the start chunk |
| global_count | 4 | the number of globals |
| chunk_count | 4 | the number of chunks |
| name_count | 4 | the name table |
| method_count | 4 | the method table |
| field_count | 4 | the field table |

The body, in order: chunks (code, constant pool, arity, local_count),
names, methods `(class, name, chunk, arity)`, fields `(class, name)`.
Constants accepted in v20: `nil`, `bool`, `int`, `float`, `string`.

`blow build file.x [file.neb]` produces the file; `blow run file.neb`
loads it without the lexer/parser. The byte sequence is deterministic for the same
program. The current hash is FNV-1a 32-bit; a cryptographic hash (BLAKE2s) and
a signature remain future work for the embedded profiles.

### 4.5 Determinism

- The maximum stack per function is computed at build time, not at runtime.
- The VM allocates nothing except from the arena.
- The step counter must be **identical on any host** for the same
  bytecode and the same input. A difference is a semantics bug.
- Execution is single-threaded in code without `thread`. The VM is not reentrant
  and does not use atomics outside the concurrency primitives in §4.8.
- Programs that use `thread` are **exempt** from these guarantees:
  the interleaving is not specified.

Evaluation order is **left-to-right, top-to-bottom**, without exceptions.
`&&` and `||` short-circuit. The rest of the expressions evaluate all their
operands.

### 4.6 Convolutions — the optimization pipeline

✅ **DECIDED** — the optimization chain is called **Convolutions**. Each pass
is a **filter**.

| Filter | What it does | Level |
|---|---|---|
| `fold-const` | folds constant expressions, including `size_of` / `align_of` / `offset_of` | L1 |
| `drop-dead` | removes code with no observable effect | L1 |
| `thread-jumps` | rewrites jumps to jumps | L1 |
| `fuse-super` | fuses frequent sequences into a single instruction | L2 |
| `specialize` | specializes generic opcodes based on the type facts from verification | L3 |
| `escape` | moves allocations that do not escape the function onto the stack | L4 |

Rules:

- The order of the filters is fixed, declared in a table in the code, not discovered
  at runtime.
- Each filter declares an input invariant and an output invariant.
- Filters are idempotent: running twice does not change the bytecode.
- Each filter has a test showing that it produces no regression on any
  workload in `BENCHMARKS.md`.
- `cube build --report=convolutions` displays what each filter changed.
- Code: `blow_pass_fold_const`, not `convolve_fold`. The metaphorical name appears in
  documentation and in output, never in identifiers.

No filter is enabled without figures from `BENCHMARKS.md`.

| Level | What it contains | When | Entry gate |
|---|---|---|---|
| L0 | nothing — correct reference | v0.1 | — |
| L1 | `fold-const`, `drop-dead`, `thread-jumps` | v0.1 | — |
| L2 | static slots, direct threading, `fuse-super` | v0.2 | L0/L1 green on all benchmarks |
| L3 | `specialize` — typed opcodes from the verification facts | v0.3 | measured gain, not estimated |
| L4 | `escape` — stack allocation | v0.3+ | proven arena pressure |

---

### 4.7 Spawn, await, and tasks

✅ **DECIDED** — cooperative tasks with a deterministic scheduler. The syntax is
reserved and documented now; execution is implemented in v0.2.

#### The model

- `spawn <call>` starts a function as a task and returns a `task` handle.
- The task does not run immediately: it enters the runnable queue, in FIFO order.
- `await` suspends the current task until the target task finishes and
  returns its value. If the task failed, the exception propagates to the
  caller.
- **A single thread of execution.** A task runs for an instruction quantum
  (default 1000, `BLOW_QUANTUM`) and is then preempted; explicit switching
  points are `await`, `yield()`, `send`, `recv`.
- Scheduler: FIFO queue, round-robin. Both the quantum and the execution order
  are deterministic, so the number of executed instructions is deterministic.

#### Example

```blow
func citeste_uart(uart: ptr UartRegs): string {
    var out = ""
    while out.len() < 64 {
        raw {
            if uart.status & RX_READY != 0 {
                out = out + byte_to_string(uart.data)
            }
        }
        yield()
    }
    return out
}

func main() {
    val job = spawn citeste_uart(regs)
    val cadru = job.await()
    print(cadru)
}
```

#### Rules

| Rule | Detail |
|---|---|
| order | tasks start in `spawn` order, run FIFO |
| `await` on a finished task | returns the value immediately, without switching |
| repeated `await` | returns the same value; the result is kept |
| `await` on itself | `E0605` |
| cancellation | `job.cancel()` marks the task; the stop happens at the next suspension point, and a later `await` gives `E0603` |
| exceptions | do not cross the task boundary; they propagate at `await` |
| unobserved task | if it finishes with an exception and nobody does `await`, the error is reported at the end of the program |
| deadlock | all tasks blocked, none runnable → `E0604` |

#### Memory

- Each task has its own frame stack, sized at build time.
- The **Gills** subsystem is shared, but allocations are serialized by the
  scheduler: there is no real concurrency, so there are no race conditions.
- The maximum number of simultaneous tasks is a build constant: 4 by default
  on the MCU profile, 64 on HOST. Exceeding it → `E0602`.

#### Why `spawn` does not use threads

| Reason | Consequence |
|---|---|
| determinism | the instruction counter remains reproducible (`BENCHMARKS.md`) |
| MCU without an OS | on Cortex-M0 there are no threads |
| no memory ordering | we do not reason about barriers between tasks |
| no locks | there is no deadlock through locks, only through cyclic waiting |

Real threads, if they ever exist, are added as a separate module on the
`host` profile, explicitly marked as nondeterministic. They do not enter the base
language.

#### Channels

Channels are shared with `thread` (see §4.8) and work identically between
tasks.

```blow
val ch = channel(cap: 8)
spawn producer(ch)
spawn consumer(ch)
```

- Fixed capacity, FIFO order, a single consumer per message.
- `send` on a full channel suspends the task, does not block the VM.
- There is no mutable shared memory between tasks.

### 4.8 Threads — real parallelism

✅ **DECIDED** — `thread` offers real parallelism, on separate execution threads.

#### The model

- `thread f(args)` starts `f` on a new thread and returns a `thread` handle.
- `t.join()` waits for the thread to finish and propagates the exception, if there
  was one.
- Threads truly run in parallel on different cores, when the platform has them.
- `spawn` inside a thread creates cooperative tasks **local to that
  thread**. Each thread has its own cooperative scheduler and its own region of
  memory in Gills.
- `spawn` and `thread` are orthogonal: `thread` = hardware parallelism,
  `spawn` = cooperative concurrency inside a thread.

#### Determinism

- Programs without `thread` remain deterministic.
- Any program with `thread` is **nondeterministic**: the interleaving order is not
  specified.
- Build `--deterministic` rejects `thread` at compile time (`E0803`).

#### Memory boundary

| Entity | Can it cross between threads? |
|---|---|
| primitives, `string` | yes, by copy |
| `list`, `map`, `class` | yes, by **move** |
| `Shared`, `atom`, `channel` | yes |
| `ref T`, `ptr T` | no → `E0801` |
| closure that captures `ref` / `ptr` | no → `E0801` |

- After a move, the value in the sender becomes unusable → `E0802`.
- Shared state is done only through `Shared` (lock on closure), `atom`
  (explicit ordering), or channels. There is no fourth way.
- `Shared` deep-copies primitives, strings, lists and maps/classes in v0; the
  target design keeps only primitives and `@repr(C)` classes. `atom T` accepts
  only primitives.
- Channels copy containers into the receiver's heap; they do not transfer
  references.

The rules above are the consequence of the fact that each thread has its own heap
(§9.1): without them, pointers between heaps would appear, and one thread's
collector would have to inspect another thread's objects.

#### `Shared` and `atom`

```blow
class Counter {
    value: u32

    func init(): Counter = Counter(value: 0)
}

func bump(c: Shared) {
    c.lock(func(x) {
        x.value += 1
    })
}

func main() {
    val counter = Shared(Counter.init())

    val t1 = thread bump(counter)
    val t2 = thread bump(counter)

    t1.join()
    t2.join()

    counter.lock(func(c) {
        print("total:", c.value)
    })
}
```

`lock` holds the lock exactly for the duration of the function it receives. You cannot
forget to unlock, because you have no access to the value outside the closure.

**v0 status:** `Shared` deep-copies primitives, strings, lists and maps/classes
between heaps instead of sharing pointers; map keys must be strings, cycles are
rejected at depth 32, and values that are not representable are rejected. The
`lock` callback receives a private deep copy; its result is stored, or the
mutated copy when it returns `nil`. Callback parameters are immutable bindings,
so in-place field mutation needs a local `var`. The callback is a non-preemptible
critical section; `yield` and `await` are rejected inside it.

```blow
val ready = atom(false)

// in one thread
ready.store(true, release)

// in another
if ready.load(acquire) {
    consume()
}
```

Available orderings: `relaxed`, `acquire`, `release`, `acqrel`, `seqcst`.
There is no default value; the ordering is always written.

#### Communication between threads

Three primitives, all safe by construction. There is no fourth way.

| Primitive | Model | Determinism |
|---|---|---|
| `channel` | FIFO messages, fixed capacity | yes, with a single consumer |
| `Shared` | shared state, access only under lock | no |
| `atom` | atomic operations with explicit ordering | no, but without locks |

**Channels.** They are the main primitive and work identically between threads and
between `spawn` tasks.

```blow
func producer(ch: channel) {
    for i in 0..100 {
        ch.send(i)
    }
    ch.close()
}

func consumer(ch: channel): u32 {
    var sum: u32 = 0
    while true {
        try {
            sum += ch.recv()
        } catch e {
            if e.code == "channel_closed" {
                break
            }
            throw e
        }
    }
    return sum
}

func main() {
    val ch = channel(cap: 8)

    val p = thread producer(ch)
    val c = thread consumer(ch)

    p.join()
    print("sum:", c.join())
}
```

Rules:

- `cap` is fixed at creation and must be at least 1. There are no unbounded
  channels; memory is thus predictable.
- `send` on a full channel suspends the sender. `recv` on an empty channel suspends
  the consumer. No message is lost and no CPU is consumed while waiting.
- `close()` lets the consumer drain what remains. In v0 the next `recv`
  returns `nil`, and a `send` on a closed channel is a runtime error. The
  catchable `E0606` exception is the v1 target.
- `select(cases, [timeout_ms])` supports receive cases (a channel), send cases
  (`{ch: c, send: v}`), a `{default: true}` arm and an optional timeout. It
  returns `[index, value]` for a receive, `[index, nil]` for a send/default and
  `nil` on timeout or when every receive case is closed.
- **A single consumer** produces a deterministic message order. With more
  consumers, the order is nondeterministic.
- The values sent follow the rules from "Memory boundary": primitives by
  copy, containers by move. In v0 a `Shared` value may contain a
  `ref`/`ptr`/slice: it becomes a reference-counted zero-copy buffer with its
  own lock, shared by every thread that materialises a view.
- `channel`, `Shared`, and `atom` handles **can** cross the boundary between
  threads. They are safe by construction, not by discipline.

**Deadlocks.** A program with threads can reach a deadlock if all threads
wait on channels. The VM cannot prove the absence of deadlock, but
the host's `limits.deadline_ms` applies to the entire program, including
the threads, and abandons execution with `E0403`. On an embedded device, this is
the safety net that prevents a deadlock from locking up the system.

#### Comparison with `spawn`

| | `spawn` | `thread` |
|---|---|---|
| execution | cooperative, one thread | separate thread, parallel |
| determinism | yes, FIFO queue | no |
| memory | the current thread's arena | own heap (GC on host) |
| cost | frame from the arena | system stack |
| cancellation | cooperative | cooperative |
| single-core MCU | yes | `E0803` |

#### Profiles

| Target | `thread` |
|---|---|
| host | pthreads / thread pool |
| multicore MCU (RP2040, STM32H7, ESP32) | threads on the second core |
| single-core MCU | `E0803` |
| `--deterministic` build | `E0803` |

#### Example

```blow
func worker(id: u32): u32 {
    var sum: u32 = 0
    for i in 0..1000 {
        sum += id * i
    }
    return sum
}

func main() {
    val t1 = thread worker(1)
    val t2 = thread worker(2)

    val a = t1.join()
    val b = t2.join()

    print(a + b)
}
```

### 4.9 Asynchronous I/O

✅ **DECIDED** — the VM integrates an I/O reactor into the scheduler.

#### The model

- The host registers a reactor: epoll on Linux, kqueue on BSD, IOCP on
  Windows, or its own callbacks on MCU.
- I/O operations are calls that **suspend the task**, not the thread:

```blow
val conn = server.accept()      // suspends the task until a connection arrives
val n    = conn.read(buf)       // suspends until there is data
conn.write(msg)                 // suspends if the socket is full
```

- The scheduler registers the descriptor in the reactor and resumes the task when
  it becomes ready.
- `spawn` and the reactor work together: a task waiting for I/O consumes no
  CPU and does not block the other tasks.

#### Consequences

| Aspect | Detail |
|---|---|
| scaling | thousands of connections with a single thread of execution |
| determinism | code with I/O is nondeterministic, like code with `thread` |
| backpressure | `read` and `write` can return less than was requested; `slice` is used |
| timeout | handled through `limits.deadline_ms` or through the host primitives |
| MCU | no reactor; host calls must be short and non-blocking |

#### Host interface

```c
typedef struct {
    int  (*register_fd)(void *ud, int fd, uint32_t events, void *token);
    int  (*unregister_fd)(void *ud, int fd);
    int  (*wait)(void *ud, int timeout_ms);
} BlowfishReactor;
```

The VM does not open files, does not create sockets, and does not know what a port is.
Everything comes through capabilities from the host, and the reactor only tells it when a
descriptor is ready.

## 5. Value model

### 5.1 Primitive types

| Type | Meaning |
|---|---|
| `nil` | the absence of a value; the only unspecified value |
| `bool` | `true` / `false` |
| `i8` … `i64` | signed integers, fixed width |
| `u8` … `u64` | unsigned integers, fixed width |
| `usize` | index/offset, the width the runtime can address |
| `f32`, `f64` | floating point (absent in the `BLOW_NO_FLOAT` build) |
| `string` | immutable sequence of bytes, length-prefixed, no imposed encoding |
| `list` | dynamic, ordered sequence |
| `map` | dictionary; **iteration order is insertion order** (from PHP) |
| `ref T` | explicit reference to a value of type `T` |
| `ptr T` | pointer to `T`, valid only inside a region granted by the host |
| `slice T` | zero-copy view `(pointer, length)` over granted memory |
| `task` | task handle, produced by `spawn`; the result is inferred |
| `thread` | execution thread handle, produced by `thread` |
| `Shared` | shared state cell between threads; access only through `lock` |
| `atom T` | atomic value, with explicit ordering on each access |
| `channel` | FIFO queue with fixed capacity, between tasks and threads |

There is no `int` type and no `float` as an alias. The width is always written.

### 5.2 Literals

- Decimal integer: `42` → implicit type `i32`.
- Override: `42u8`, `0xFFu16`.
- Float: `3.14` → `f64`; `3.14f32` for `f32`.
- String: `"text"`, with escapes `\n \t \\ \" \0 \xNN \u{...}`.
- `true`, `false`, `nil`.
- `nil` is also the null pointer value: any `ptr T` can be `nil`, and
  dereferencing it produces `E0303`. There is no second word for
  null.
- List: `[1, 2, 3]`.
- Map: `{ "a": 1, b: 2 }` — identifier keys are strings; computed
  keys are written in parentheses: `{ (k): v }`.
- Class: `Point(x: 1, y: 2)`.

### 5.3 Typing rules

🟡 **PROPOSED** — optional typing, checked at load time.

- Type annotations are optional.
- Where they exist, they are checked **before execution**, not at runtime.
- Without an annotation, the value has the dynamic type of the current value.
- No implicit conversion. `1 + 1.0` is error `E0205`.
- No truthiness: `if` requires `bool`, `&&`/`||` require `bool`.
- `==` compares values of the same type; different types → `false` for
  `nil`s and error `E0203` in all other cases.

### 5.4 Value semantics

- `class`es are **values**, like C structs: assignment copies.
- `string`, `list`, `map` are **runtime-managed references**, because
  they have variable size. Copying them copies the reference, not the content.
- When you want indirection to a value of type `class`, you ask for it explicitly: `ref Point`.

This distinction is visible in typing: `Point` vs `ref Point`, not hidden.

---

## 6. Grammar

✅ DECIDED as general form (C style with braces); 🟡 the details below.

Notation: EBNF, `{ x }` = zero or more, `[ x ]` = optional.

### 6.1 Program

```ebnf
program     ::= { useDecl } { stmt } EOF

stmt        ::= decl | ctrlStmt | simpleStmt | block | rawStmt

decl        ::= constDecl | valDecl | varDecl | funcDecl
              | classDecl | enumDecl | interfaceDecl
              | externDecl | nativeDecl

ctrlStmt    ::= ifStmt | whileStmt | forStmt | matchStmt | tryStmt
              | repeatStmt | waitStmt

simpleStmt  ::= assignStmt | exprStmt | returnStmt
              | breakStmt | continueStmt | throwStmt

block       ::= "{" { stmt } "}"
rawStmt     ::= "raw" block
exprStmt    ::= expr
```

`use` appears only at the beginning of the file, before any other statement.
The rest of the declarations can appear anywhere inside a block.

Top-level statements are allowed: a script can have direct code,
not only declarations.

### 6.2 Declarations

```ebnf
useDecl     ::= "use" path [ "as" IDENT ]
path        ::= IDENT { "::" IDENT } [ "::" "*" ]

constDecl   ::= "const" IDENT ":" type "=" constExpr
valDecl     ::= "val" IDENT [ ":" type ] "=" expr
varDecl     ::= "var" IDENT [ ":" type ] "=" expr

funcDecl    ::= [ "pub" ] ( "func" | "fn" ) IDENT "(" [ params ] ")" [ ":" type ] funcBody
funcBody    ::= block | "=" expr
params      ::= param { "," param } [ "," ]
param       ::= IDENT ":" type

classDecl   ::= [ "pub" ] { annotation } "class" IDENT [ "from" ifaceList ] "{" { classItem } "}"
ifaceList   ::= IDENT { "," IDENT }
annotation  ::= "@repr(C)" | "@device" | "@volatile"
              | "@endian(" ( "big" | "little" ) ")"
classItem   ::= field | method
field       ::= IDENT ":" type
method      ::= [ "pub" ] ( "func" | "fn" ) IDENT "(" [ params ] ")" [ ":" type ] funcBody

interfaceDecl ::= [ "pub" ] "interface" IDENT "{" { methodSig } "}"
methodSig     ::= ( "func" | "fn" ) IDENT "(" [ params ] ")" [ ":" type ]

enumDecl    ::= [ "pub" ] "enum" IDENT ( enumInt | enumTag )
enumInt     ::= ":" type "{" { variantInt } "}"
variantInt  ::= IDENT [ "=" constExpr ]
enumTag     ::= "{" { variantTag } "}"
variantTag  ::= IDENT [ "(" [ type { "," type } ] ")" ]

constExpr   ::= expr
```

`externDecl` and `nativeDecl` are defined in §15.2 and §15.3.

`constExpr` is an ordinary expression, with semantic restrictions: no host
calls, no allocation, no access to external memory. It is evaluated at build
time.

Rules:

- `val` → immutable binding. `var` → mutable binding.
- `const` → constant expression, evaluated at load time.
- Initialization is **mandatory** at declaration. There are no zero values.
- `self` is implicit in methods; it is not declared in the parameter list.
- Methods live in the body of the `class`, not in a separate `impl` block.
- `func(x) = e` is an expression body; `func(x) { ... }` is a block body. Both
  are accepted anywhere a function is required, including for lambdas.
- `fn` is an **accepted alias** for `func`, in any position: declaration,
  method in `class`, lambda. The canonical form remains `func`, and `cube fmt`
  rewrites any `fn` to `func`. Error messages use `func`.
- There is no inheritance. `class` = data + functions, with value semantics.

### 6.3 Classes

A class contains fields and functions. There is no `impl` block, no
inheritance, no implicit vtable.

```blow
class Ring {
    items: list
    head: usize

    func empty(): Ring = Ring(items: [], head: 0)

    func push(v: u8): bool {
        if self.items.len() >= 64 {
            return false
        }
        self.items.push(v)
        return true
    }

    func len(): usize = self.items.len()
}
```

- Instantiation uses call syntax with named arguments:
  `Ring(items: [], head: 0)`.
- `self` is available implicitly. If a function does not use it, it can also be
  called as an associated function: `Ring.empty()`.
- Mutability depends on the binding, not the signature: on a `val`, any method
  that modifies `self` is error `E0207`; on a `var`, it is allowed.
- A type's methods live in the same chunk as the type. You cannot add methods
  to a type defined in another cube.

### 6.4 Enums

✅ **DECIDED** — two forms, both with zero cost.

Form 1, C-compatible, with a mandatory base type:

```blow
enum State: u8 {
    Idle
    Running
    Fault = 0xFF
}
```

Form 2, tagged union, without a base type, with at least one variant with a payload:

```blow
enum Event {
    Tick(u32)
    PinChange(u8, bool)
    Fault(u16)
}
```

Disambiguation: the presence of `:` after the name selects form 1; its absence
selects form 2. The parser decides with a single lookahead token.

Variants are separated by newline, like any other declaration. Commas
appear only in lists of types and values.

Layout for form 2: discriminant + maximum payload, aligned; `size_of`
known statically.

### 6.5 Control

```ebnf
ifStmt      ::= "if" expr block [ "else" ( ifStmt | block ) ]
whileStmt   ::= "while" expr block
forStmt     ::= "for" IDENT [ "," IDENT ] "in" expr block
repeatStmt  ::= "repeat" block "until" expr
waitStmt    ::= "wait" "until" expr
matchStmt   ::= "match" expr "{" { matchArm } "}"
matchArm    ::= pattern block
tryStmt     ::= "try" block "catch" IDENT block
returnStmt  ::= "return" [ expr ]
breakStmt   ::= "break"
continueStmt::= "continue"
throwStmt   ::= "throw" expr

pattern     ::= "_"
              | literal
              | IDENT
              | IDENT "(" [ pattern { "," pattern } ] ")"
```

`match` arms are blocks, like any other block in the language. There is no
`=>` and there are no commas between arms.

Notes:

- `else` accepts either a block or another `if`. Thus `else if` produces chains
  without a separate keyword; the formatter keeps the flat form.
- The mandatory braces eliminate the "dangling else" problem: an `else` always
  belongs to the block it follows.
- `repeat` checks the condition at the end, so the body runs at least once.
- `wait until` suspends the task until the expression becomes true (see
  §7.10); v0 implements the wait as a `yield` loop.

`match` on an enum is checked for **exhaustiveness** at load time
(`E0206`). `_` covers the rest.

`for … in` iterates over `list`, `map` (as key/value pairs, insertion
order), or the range `a..b` / `a..=b`.

### 6.6 Expressions

```ebnf
expr        ::= rangeExpr
rangeExpr   ::= orExpr [ ( ".." | "..=" ) orExpr ]
orExpr      ::= andExpr { "||" andExpr }
andExpr     ::= cmpExpr { "&&" cmpExpr }
cmpExpr     ::= bitorExpr { cmpOp bitorExpr }
bitorExpr   ::= bitxorExpr { "|" bitxorExpr }
bitxorExpr  ::= bitandExpr { "^" bitandExpr }
bitandExpr  ::= shiftExpr { "&" shiftExpr }
shiftExpr   ::= addExpr { ( "<<" | ">>" ) addExpr }
addExpr     ::= mulExpr { ( "+" | "-" ) mulExpr }
mulExpr     ::= castExpr { ( "*" | "/" | "%" ) castExpr }
castExpr    ::= unaryExpr { "as" type }
unaryExpr   ::= ( "-" | "!" | "~" | "ref" | "spawn" | "thread" ) unaryExpr | postfixExpr
postfixExpr ::= primary { "." IDENT | "[" expr "]" | "(" [ args ] ")" }

cmpOp       ::= "==" | "!=" | "<" | "<=" | ">" | ">="

primary     ::= literal | "nil" | IDENT | "(" expr ")"
              | funcLiteral
              | "[" [ expr { "," expr } [ "," ] ] "]"
              | mapLit

funcLiteral ::= ( "func" | "fn" ) "(" [ params ] ")" [ ":" type ] funcBody
mapLit      ::= "{" [ mapEntry { "," mapEntry } [ "," ] ] "}"
mapEntry    ::= mapKey ":" expr
mapKey      ::= IDENT | literal | "(" expr ")"
args        ::= arg { "," arg } [ "," ]
arg         ::= [ IDENT ":" ] expr

assignStmt  ::= lvalue assignOp expr
lvalue      ::= IDENT { "." IDENT | "[" expr "]" }
assignOp    ::= "=" | "+=" | "-=" | "*=" | "/=" | "%="
              | "&=" | "|=" | "^=" | "<<=" | ">>=" | "??="
```

Precedence is **the one from Rust**, not the one from C. The reason: `a & b == c`
in C means `a & (b == c)`, which is a classic source of bugs. Here the bitwise
operators bind more tightly than comparisons.

Notes:

- **There are no `&` and `*` as pointer operators.** The address is taken with `ref x`;
  reading and writing through a scalar pointer is done with `p.read()` and
  `p.write(v)`. The fields of a pointer to a class are accessed directly: `p.field`.
- **There are no class literals with braces.** Instantiation is a call with
  named arguments: `Point(x: 1, y: 2)`. This completely eliminates the
  `if x { }` ambiguity — a `{` after a condition is always a block.
- **`spawn` is a prefix operator**, not a declaration: `spawn citeste(uart)`.
- **Lambdas** use the same keyword as functions:
  `func(x: i32) = x * x`.

### 6.7 Types

```ebnf
type        ::= "ref" type | "ptr" [ "volatile" ] type | "slice" type | "atom" type | baseType
baseType    ::= "bool" | "string" | "list" | "map" | "any" | "task"
              | "thread" | "Shared" | "channel"
              | intType | floatType | IDENT
intType     ::= "i8" | "i16" | "i32" | "i64"
              | "u8" | "u16" | "u32" | "u64" | "usize"
floatType   ::= "f32" | "f64"
```

`task` is a task handle, produced by `spawn`. The type of the value returned by
`await` is inferred from the spawned function, so it is never written manually:

```blow
val job = spawn citeste(uart)   // task, with string result
val cadru = job.await()          // string
```

Layout intrinsics, available as special forms:

- `size_of(Type)` — the size in bytes. Implemented for numeric types and
  fixed-layout classes.
- `align_of(Type)` — the alignment.
- `offset_of(Type, field)` — the offset of a field.

These are evaluable in `constExpr`.

### 6.8 Newline and canonical form

✅ **DECIDED** — no semicolon.

A newline terminates a statement if the last token of the line is:
an identifier, a literal, `)`, `]`, `}` or a postfix operator. Otherwise, the line
continues. The rule is deterministic and is applied identically by the lexer.

Consequences:

- There is no `;` anywhere in the language.
- Declarations, fields, and enum variants are separated by newline.
- Commas appear only in lists: parameters, arguments, list and map elements.
- Indentation is 4 spaces, enforced by `cube fmt`.
- Blocks always use braces, even for a single statement.

This section reverses the early decision with mandatory semicolons.
The reason for the change: readability became a first-class requirement,
and the rule above is deterministic without being ambiguous.

### 6.9 Modules and `use`

There is no `mod` keyword. The file structure is the module structure.

| File | Module |
|---|---|
| `src/lib.x` | the root of the cube |
| `src/uart.x` | `uart` |
| `src/net/tcp.x` | `net::tcp` |

The first segment of a `use` path is the name of a cube declared in
`cube.toml` or the current cube. The remaining segments are modules.

| Form | Effect |
|---|---|
| `use hal::uart` | brings the name `uart` into scope |
| `use hal::uart as serial` | brings the name under another identifier |
| `use hal::*` | brings all `pub` names from `hal` |
| `use hal::net::tcp` | nested modules |

Rules:

- `use` is allowed only at file level, before any other declaration.
- `use` brings only `pub` names. A name without `pub` cannot be imported.
- Conflict between a name brought in through `::*` and a local name: the local one
  wins, without error.
- Conflict between two `::*` for the same name: build error (`E0213`).
- `cube fmt` sorts `use` declarations and groups them.
- Recommendation: explicit imports in cubes. `::*` is for short scripts
  and the REPL, where non-local resolution costs nothing.

```blow
use hal::uart
use hal::gpio as pin
use core::math::*

func main() {
    uart.init(115200)
    pin.set(5, true)
    print(max(1, 2), min(3, 4))
}
```

---

## 7. Semantics of operations

### 7.1 Integer arithmetic

✅ **DECIDED** — overflow detected.

- `+ - * / %` on integers check for overflow; overflow → `E0304`.
- Explicit wraparound operators: `+%`, `-%`, `*%` (from Rust).
- Division by zero → `E0302`.
- Shifts with an amount ≥ the type width → `E0305`.

The reason: on an embedded system, a silent overflow is a control bug that
shows up hours after testing. We prefer to stop execution.

### 7.2 Floating-point arithmetic

- `f32` and `f64` follow IEEE 754.
- No implicit conversion between integers and float; `as` is used.
- `as` between float and integer truncates toward zero, explicitly.
- `NaN` is not equal to anything, including itself.

### 7.3 Strings

- Immutable, length-prefixed, without a NUL terminator as semantics.
- `.len()` → the number of bytes.
- Indexing `s[i]` → `u8`.
- `+` between two `string` → concatenation. Any other operand → `E0203`.
- No imposed encoding; UTF-8 is a host convention, not a language one.

### 7.4 Lists and maps

#### Indexing

| Expression | Result |
|---|---|
| `a[i]`, valid index | the element |
| `a[i]`, index out of bounds | `E0301` |
| `a[i] = v`, `i < len` | overwrites |
| `a[i] = v`, `i >= len` | `E0301`; there is no auto-extension |
| `m[k]`, existing key | the value |
| `m[k]`, missing key | `nil` |
| `m[k] = v` | inserts or overwrites |

A list grows only through `push(v)`. There is no `a[] = v` as in PHP.

The asymmetry between list and map is intentional: the list is dense, so an index
out of bounds is an error; the map is sparse, so a missing key is `nil`.

Map keys can be `string`, integers, or `bool`. Any other type → `E0203`.

#### Dot access

`m.name` is equivalent to `m["name"]`.

- Method names are **reserved** on maps: `get`, `has`, `delete`,
  `clear`, `keys`, `values`, `entries`, `each`, `len`, `is_empty`, `merge`,
  `copy`. For a key with the same name, use `m["get"]`.
- On `class`, `p.x` is the declared field, not a key.
- On `any`, access is generic: the VM checks at runtime whether the value is a
  map or a class.
- A nonexistent key read with dot returns `nil`, like `m[k]`. The accepted
  consequence is that a typo in a map does not produce an error. For structures with a
  fixed schema, use `class`, where a typo is `E0208`.

#### Methods on `list`

| Method | Effect |
|---|---|
| `push(v)` | appends at the end |
| `pop()` | removes the last element |
| `insert(i, v)` | inserts at position `i` |
| `remove_at(i)` | deletes the element at `i` |
| `len()` / `is_empty()` | size |
| `contains(v)` / `index_of(v)` | search |
| `slice(from, to)` | new sub-list |
| `concat(other)` or `a + b` | new list; the originals are left untouched |
| `reverse()` / `sort()` / `sort_by(f)` | sorting |
| `map(f)` / `filter(f)` / `fold(init, f)` | functional transformations |
| `join(sep)` | string |
| `copy()` | independent copy |
| `list.filled(n, v)` | list of `n` elements |
| `list.grid(dims, v)` | N-dimensional matrix, with independent dimensions |

```blow
val nums = [1, 2, 3, 4]
val evens = nums.filter(func(x) = x % 2 == 0)
print(evens.join(","))
```

#### Methods on `map`

| Method | Effect |
|---|---|
| `get(k, default?)` | the value or `default` (`nil` by default) |
| `has(k)` | `true` if the key exists |
| `delete(k)` | deletes the key |
| `clear()` | empties the map, keeps the object |
| `keys()` / `values()` / `entries()` | in insertion order |
| `each(f)` | iterates with `f(key, value)` |
| `len()` / `is_empty()` | size |
| `merge(other)` | new map |
| `copy()` | independent copy |

`for` remains the canonical form of iteration; `each` is for call chains.

#### Construction and multidimensional

```blow
val grid = [
    [1, 2, 3]
    [4, 5, 6]
]

var cube = list.grid([3, 4, 5], 0)
cube[1][2][3] = 7
```

`list.filled(3, [])` would put the same list three times, a classic trap.
For matrices, use `list.grid(dims, v)`, which creates independent
dimensions.

#### Memory

- Growing a list doubles the capacity. On the MCU profile, preallocate with
  `list.filled(n, v)`.
- An element is a `BlowfishValue` (24 bytes with the string variant). A list
  of 256 `u8` occupies
  approximately 4 KiB, not 256 bytes. For raw buffers, use `slice u8`
  over host-granted memory.
- Homogeneous lists are specialized to typed opcodes; mixed ones fall back
  to generic opcodes.
- Exceeding the maximum capacity in the MCU profile → `E0310`.

### 7.5 Classes and methods

- Assignment copies the value: `class` has value semantics, like `struct` in C.
- `==` comparison between instances compares field by field (only if all
  fields are comparable; otherwise `E0203`).
- `self` is implicit. There is no `mut` in the signature: a method can modify
  `self` if the binding it is called on is a `var`. On a `val`, any
  method that writes to `self` produces `E0207`.
- A function from the class body that does not use `self` can also be called
  associated: `Ring.empty()`.
- `@repr(C)` guarantees the ABI layout of an equivalent C `struct`.
- `@device` marks all field accesses as volatile.
- No inheritance, no implicit vtable.
- `p.to_map()` returns a copy-map with the field names as keys. It is a
  snapshot copy, not a view: modifying the map does not touch the object.
- There is no dynamic access to fields (`p["x"]`). For that, use
  `to_map()`, so that checking of declared fields stays intact.

### 7.6 Pointers

A pointer is a fat value: `(region, generation, offset)`, not a raw
address. The numeric address never appears in a value visible to the script.

- `p.field` auto-dereferences: `regs.status`.
- `p.read()` reads the value from a pointer to a scalar; `p.write(v)` writes
  it. Both require `raw` context.
- `ref x` produces a `ptr T` to a variable. Its validity is lexical:
  the pointer cannot be stored in a variable that lives longer than the
  target. Checked at build time (`E0212`).
- Arithmetic is scaled by `size_of(T)`: `p + 1` advances by one element.
- `p + n` outside the region → `E0211` at build time if the offset is constant,
  `E0307` at runtime otherwise.
- `p - q` between pointers in the same region → `i64`, number of elements.
- Comparison is allowed only between pointers in the same region.
- `p == nil` is the only null test. There is no truthiness on pointers.
- A pointer **cannot be fabricated from an integer**. The only sources are
  `ref x`, a grant from the host, or a field of an existing pointer.

### 7.7 `raw`

Dereferencing a `ptr` is allowed only in `raw` context:

```blow
raw {
    val status = regs.status
    regs.data = value
}
```

| Operation | Requires `raw` | Reason |
|---|---|---|
| read/write through `ptr` | yes | access to memory outside the VM |
| `volatile` access | yes | observable effects outside the VM |
| conversion between pointer types | yes | layout reinterpretation |
| unaligned access | yes | can fault on the target |
| `at_unchecked(n)` | yes | removes a manually proven bounds check |

Outside `raw`, the compiler rejects the operation with `E0210`. The motivation is
not bureaucratic: the audit surface becomes `grep -n 'raw {'`, and code that does not
touch hardware cannot touch hardware by mistake.

**`raw` does not disable checks.** Bounds, alignment, and generation are
still checked. `raw` only demands that the intent be explicit.
Otherwise we would have UB, and the whole memory model would be decoration.

### 7.8 `slice T`

`slice T` is a zero-copy view over host-granted memory: the pair
`(ptr T, usize)`.

- It is obtained from the host via `blow_make_slice`, or by cast from a `ptr T`
  in `raw`.
- `s.len()` → the number of elements.
- `s[i]` → element `i`; index out of bounds → `E0301`.
- `s[i] = v` → write; requires `raw`, like any access to external memory.
- `s.sub(from, to)` → sub-slice, without copying.
- `s as ptr T` → pointer to the first element, only in `raw`.
- The bounds check uses the length of the slice, not of the region, so it is
  stricter and can be hoisted out of loops.

```blow
func checksum(frame: slice u8): u16 {
    var sum: u16 = 0
    raw {
        for i in 0..frame.len() {
            sum = sum + frame[i] as u16
        }
    }
    return sum
}
```

Representation: 12 bytes on 32-bit (`ptr` 8 + `len` 4). A `nil` slice has
length 0 and a `nil` pointer.

### 7.9 Output: `print`, `write`, `str`

`print` does not write anywhere by default. The host injects a sink via
`BlowfishConfig.output`. Without a sink, the call produces `E0502`.

| Function | Behavior |
|---|---|
| `print(...)` | arguments separated by a space, newline at the end |
| `write(...)` | same, without newline |
| `str(x)` | the textual representation of a value |

- `print()` without arguments writes only a newline.
- `print` returns `nil`.
- `nil` prints as `nil`, `true`/`false` as `true`/`false`, raw strings
  without quotes, lists as `[...]`, maps as `{...}`.
- `str` and `print` use the **same** formatter. There are no two textual
  representations of the same value.
- `f64` formatting is delegated to the host via `format_float`. Without it, or in
  the `BLOW_NO_FLOAT` build, there is no float to format.
- `BLOW_NO_PRINT` completely removes `print`, `write`, and `str` from the build.
- They are reserved builtins; they cannot be redefined.

The one-space separator compensates for the absence of string interpolation:
`print("pin =", pin)`.

`print` does not affect the instruction counter, so it does not break determinism, but
it can dominate real time. No workload in `BENCHMARKS.md` prints in
a loop.

### 7.10 `repeat`, `until`, and `wait until`

#### `repeat { } until cond`

Loop with the test at the end. The body runs at least once, then repeats
as long as the condition is false.

```blow
var attempts = 0

repeat {
    attempts += 1
    val ok = try_connect()
} until ok or attempts >= 3

print("attempts:", attempts)
```

- Equivalent to `{ body } while not cond`, but without duplicating the condition.
- `break` and `continue` work as in any loop.
- The condition is evaluated after each execution of the body, including after the first.
- There is no inverted form `until cond { } repeat`. A single order.

#### `wait until cond`

It suspends the current task until the expression becomes true. The v0
implementation lowers it to `while !cond { yield() }`: cooperative tasks make
progress between checks, but it is a polling loop rather than a true scheduler
suspension and it has no deadline yet. The target design is a real suspension
without consuming CPU.

```blow
wait until queue.len() > 0
val item = queue.pop()
```

- Intended for cooperative tasks (`spawn`) and the main task. v0 does not yet
  reject it in a `thread` with `E0804`; there it simply polls.
- The condition must be an expression without side effects. Function
  calls with effects left in the condition are rejected at build time (`E0203`).
- The scheduler re-evaluates the condition on each pass, in a deterministic order.
- The host deadline (`limits.deadline_ms`) also applies to the wait; on
  exceeding → `E0403`.
- A `wait until` with an always-false condition is a deadlock and ends through the
  deadline, not by blocking the VM.

The difference from `while`:

| | `while not cond { }` | `wait until cond` |
|---|---|---|
| CPU consumption | yes, active loop | no, task suspended |
| blocks other tasks | no, the quantum preempts it | no |
| used outside tasks | yes | no |

### 7.11 Builtins

Builtins are reserved: they cannot be redefined and cannot be shadowed.

| Name | Form | Meaning |
|---|---|---|
| `print(...)` | function | output with newline, through the host sink (§7.9) |
| `write(...)` | function | output without newline |
| `str(x)` | function | textual representation, same formatter as `print` |
| `yield()` | function | gives up the remaining timeslice to the scheduler |
| `channel(cap: n)` | constructor | FIFO channel with fixed capacity (§4.8) |
| `Shared(v)` | constructor | shared state cell (§4.8) |
| `atom(v)` | constructor | atomic value with explicit ordering (§4.8) |
| `list.filled(n, v)` | constructor | list of `n` elements |
| `list.grid(dims, v)` | constructor | N-dimensional matrix |
| `size_of(T)` | special form | size in bytes, folded at build time |
| `align_of(T)` | special form | the alignment |
| `offset_of(T, field)` | special form | the offset of a field |
| `Error(code: s, message: s)` | builtin class | the canonical error for `throw` |

`Error` has two fields:

```blow
class Error {
    code: string
    message: string
}
```

`throw` accepts any value, but if the value is not an `Error`, the VM wraps it
in one with `code = "non_error"` and `message = str(value)`.
Thus `catch e` always guarantees that `e.code` and `e.message` exist.

### 7.12 Interfaces

An interface is a set of signatures, without state.

```blow
interface Drawable {
    func draw(surface: ref Surface)
    func bounds(): Rect
}

class Sprite from Drawable {
    x: f32
    y: f32
    tex: Texture

    func draw(surface: ref Surface) {
        surface.blit(self.tex, self.x, self.y)
    }

    func bounds(): Rect = Rect(x: self.x, y: self.y, w: 32.0, h: 32.0)
}
```

- A class can implement multiple interfaces: `class X from A, B`.
- All declared methods must be implemented, with an identical signature.
  If any is missing → `E0214`.
- `from` accepts only interfaces. `class A from B` where `B` is a class → `E0215`.
- Interfaces have no fields and cannot be instantiated.
- There is no state inheritance between classes. Composition remains the only way to
  reuse implementation.

#### Values of interface type

A `Drawable` is a **reference**, not a copyable value:

```blow
val d: Drawable = sprite     // wraps the value in the heap
```

- Wrapping happens only once, at the conversion from class to interface.
- `d.draw(s)` is virtual dispatch: one indirection, fixed cost.
- `d` can be `nil`; a call on `nil` → `E0303`.
- The interface exposes only the declared methods, not the class fields.
- Wrapping allocates from the heap. In tight loops, keep the reference, do not reconvert
  on every iteration.

---

## 8. Errors

### 8.1 Two layers

✅ **DECIDED**

| Layer | Mechanism |
|---|---|
| Script | `try` / `catch`, `throw` |
| C boundary | `BlowfishStatus` + `blow_last_error` |

Exceptions never cross the C boundary. Every host call returns
a status; the VM turns the status into an exception only if the script asked
for it explicitly through a wrapper.

### 8.2 Code table

| Code | Meaning |
|---|---|
| `E0001` | invalid token |
| `E0101` | unexpected token |
| `E0102` | expected construct (with detail) |
| `E0110` | unclosed block |
| `E0201` | undefined variable |
| `E0202` | undefined function |
| `E0203` | incompatible type |
| `E0204` | wrong arity |
| `E0205` | implicit conversion forbidden |
| `E0206` | non-exhaustive `match` |
| `E0207` | assignment to immutable binding |
| `E0208` | non-existent field |
| `E0209` | duplicate declaration in the same scope |
| `E0216` | value that cannot be called |
| `E0217` | unknown type or name that is not a type |
| `E0218` | non-existent method on type |
| `E0220` | `break` / `continue` outside a loop |
| `E0301` | index out of bounds |
| `E0302` | division by zero |
| `E0303` | `nil` dereference |
| `E0304` | integer overflow |
| `E0305` | invalid shift |
| `E0210` | dereference outside `raw` |
| `E0211` | pointer outside the region (proved at build) |
| `E0212` | pointer lifetime exceeded |
| `E0213` | ambiguous name between two glob imports |
| `E0214` | unimplemented interface method |
| `E0215` | `from` used with a class instead of an interface |
| `E0306` | unaligned access |
| `E0307` | access outside the granted region |
| `E0310` | maximum list capacity exceeded (MCU profile) |
| `E0601` | `spawn` unavailable in this build |
| `E0602` | task limit reached |
| `E0603` | `await` on a cancelled task |
| `E0604` | deadlock: no runnable task |
| `E0605` | `await` on its own task |
| `E0606` | closed channel |
| `E0801` | `ref` or `ptr` crosses the thread boundary |
| `E0802` | value used after move |
| `E0803` | `thread` unavailable on this profile or build |
| `E0804` | `wait until` used in a thread |
| `E0901` | `native` block without a capability declared in `cube.toml` |
| `E0902` | `extern` symbol unresolved at link time |
| `E0903` | incompatible signature between `extern` and the C symbol |
| `E0401` | step limit reached |
| `E0402` | memory limit reached |
| `E0403` | deadline exceeded |
| `E0404` | maximum call depth |
| `E0501` | error reported by host |
| `E0502` | capability denied |

Codes are stable and are never renumbered.

### 8.3 Diagnostic structure

```c
typedef struct {
    const char *code;      // "E0203"
    BlowfishSpan   span;      // line, column, offset, length
    const char *message;   // short text
    const char *hint;      // fix suggestion, may be NULL
    const char *chunk;     // name of the source
} BlowfishError;
```

JSON representation, for consumption by tools and agents:

```json
{
  "code": "E0203",
  "severity": "error",
  "chunk": "script.x",
  "span": { "line": 12, "col": 5, "offset": 187, "len": 8 },
  "message": "cannot add i32 and f64",
  "hint": "use `as f64` on the left operand"
}
```

---

## 9. Memory model — Gills

✅ **DECIDED** — the memory subsystem is called **Gills**.

Gills comprises: the internal arena, the regions granted by the host, the
pointer model, accounting and revocation. It is not a garbage collector.

The name appears only in documentation and diagnostics; the code prefix
remains `blow_`.

The principle that holds everything together: **the host is the kernel, the
script is an unprivileged process.** The script has arbitrary memory access
inside the regions granted by the host, and to nothing else.

### 9.1 Two memory models

Memory depends on the profile, because the requirements are opposite: an MCU
has fixed RAM and a script that lives for milliseconds; a server has variable
RAM and a process that lives for weeks.

| Profile | Model | Reset |
|---|---|---|
| MCU | linear arena | on `blow_vm_reset` |
| host | **mark-sweep GC** | automatic collection |
| host `--no-gc` | linear arena | on `blow_vm_reset` |

#### Arena (MCU and `--no-gc`)

- Objects of variable size (`string`, `list`, `map`, closure, `ref`
  instances) are allocated linearly from the arena.
- The arena comes from the host: a fixed buffer on the MCU, `alloc`/`dealloc` on HOST.
- No individual free. The arena is reset as a whole, at
  `blow_vm_reset` or at `blow_vm_free`.
- All allocations go through `BlowfishAllocator`.

Accepted implication: a script that creates objects in a loop consumes arena
until reset. On embedded this is correct: scripts are short and run within a
known budget.

#### Mark-sweep (host)

- Each thread has its **own heap**. There are no objects shared between heaps.
- The collector runs in small steps between VM instructions, with a configurable
  time budget (`gc_budget_us`). There are no long pauses.
- Write barriers when storing a reference into an old object.
- Root set: globals, frame stacks, live tasks, and the handles
  held by the host.
- `blow_gc_collect(vm)` forces a full collection (useful in tests).
- `blow_gc_stats(vm)` reports bytes used, bytes collected, number of
  cycles.

#### The rule that keeps threads separate

For the heaps to remain independent, values shared between threads cannot
contain references to the heap:

- `Shared` accepts only primitives and `@repr(C)` classes (fixed layout, no
  references).
- `atom T` accepts only primitives.
- Channels **copy** containers into the destination's heap. No references
  are transferred.

Thus there are no pointers between heaps, and a thread's collector does not
have to inspect another thread's objects.

### 9.2 Granted regions

| Field | Meaning |
|---|---|
| `id` | stable identifier, allocated by the VM |
| `generation` | incremented on revocation; detects stale pointers |
| `base`, `len` | the covered range |
| `perms` | READ / WRITE / DEVICE |
| `endian` | native / big / little |
| `name` | appears in diagnostics |

- Default: **zero regions**. A script without grants cannot touch memory
  outside the VM.
- `DEVICE` implies volatile access and forbids any caching done by the VM.
- Regions are granted via `blow_grant` and withdrawn via `blow_revoke`.
- The maximum number of simultaneous regions is a build constant (default 8
  on the MCU profile).

### 9.3 Pointer representation

A pointer occupies **8 bytes**, regardless of the target type:

| Field | Bits | Purpose |
|---|---|---|
| `region` | 16 | index into the region table; the arena has index 0 |
| `generation` | 16 | increments on revocation; detects stale pointers |
| `offset` | 32 | offset in bytes from `base` |

- `nil` = `region: 0xFFFF, generation: 0, offset: 0`. A single test: `p == nil`.
- A region is limited to 4 GiB. Enough for embedded, and the pointer
  stays 8 bytes on the host too.
- The target type is not stored: it is static, from `ptr T`.

#### `ref` and `ptr`

They have **the same representation**. The difference is at the verification level:

| Type | Source | What the compiler can prove | Requires `raw` |
|---|---|---|---|
| `ref T` | `ref x` (internal memory) | lexical lifetime | no |
| `ptr T` | host grant, field of another `ptr` | only that it is in a live region | yes |

For `ref`, the checks can be eliminated at build when the compiler can prove
them. For `ptr`, they always remain active.

#### Operations

| Operation | Syntax | Checks |
|---|---|---|
| field access | `uart.status` | bounds, alignment, generation |
| scalar read | `p.read()` | idem |
| scalar write | `p.write(v)` | idem + WRITE permission |
| indexing | `buf[i]` | bounds |
| arithmetic | `p + n`, `p - n` | on dereference |
| difference | `p - q` | same region |
| comparison | `p == q`, `p < q` | same region |
| internal address | `ref x` | lexical |
| type conversion | `p as ptr Frame` | only in `raw`, alignment at runtime |

Forbidden by construction: a `ptr` forged from an integer, arithmetic outside
the region, comparison between different regions, `*`, `/`, `%` on pointers.

#### The checks of an access

1. `region != 0xFFFF`
2. `region < region_count`
3. `generation == regions[region].generation`
4. `offset + width <= regions[region].len`
5. `offset % align_of(T) == 0`

For a write, the `perms & WRITE` check is added. For `@device` or
`volatile`, the access uses the volatile opcode.

The cost is 4–6 instructions per access, roughly 10–15 cycles on a
Cortex-M0. It is reduced by: keeping the region base in a VM register,
hoisting out of loops, eliminating at build when the offset and alignment are
proven, and explicit `at_unchecked(n)` in `raw`.

#### The `volatile` modifier

`ptr volatile T` forces volatile access on any read or write through that
pointer. For a `@device` class, the modifier is implicit.

#### The C boundary

The host is not allowed to take on faith a pointer coming from the script:

```c
void *addr; size_t len;
if (blow_ptr_resolve(vm, value, &addr, &len) != BLOW_OK) {
    return BLOW_ERR_RUNTIME;
}
```

`blow_ptr_resolve` applies the same five checks. A pointer to a revoked
region becomes `BLOW_ERR_RUNTIME`, not a segfault.

### 9.4 `raw` and what it does not change

The syntax and the operation list are in §7.7. The verification rule:

- Dereferencing outside a `raw` block → `E0210`, at build.
- `raw` **does not** disable bounds checks, alignment or generation checking.
  The checks remain active, because they are the "no UB" guarantee. `raw`
  only requires the intent to be explicit and auditable.

### 9.5 Volatile and fences

- `@device` on a class → all field accesses are volatile.
- `@volatile` on a field → only that field.
- Dedicated opcodes (`u32_load_vol`, `u32_store_vol`); the VM accesses through
  the `volatile` qualifier in C, so the host cannot optimize the access away.
- `fence()`, `fence_acquire()`, `fence_release()`.
- The compiler does not reorder volatile accesses among themselves, nor around a
  fence. Fences are translated through platform macros (`BLOW_BARRIER_FULL`
  etc.) defined in the porting adapter.

### 9.6 Alignment and width

- Dereferencing requires the natural alignment of the target type; otherwise `E0306`.
- `read_unaligned` / `write_unaligned` are available in `raw`, for
  packed formats.
- The access width must match the type: `ptr u32` produces a 4-byte access,
  not 1 or 8.

### 9.7 Bits

C-style bitfields are **forbidden**: their layout is implementation-defined and
varies between compilers. Instead, methods on integers:

```blow
var ctrl = regs.ctrl
ctrl = ctrl.with_bits(0, 2, mode)     // writes 2 bits at offset 0
val mode = ctrl.bits(0, 2)            // reads 2 bits
```

When `offset` and `width` are constants — that is, almost always — the mask and
shift fold at build, and the resulting bytecode is identical to what is
written by hand in C.

### 9.8 Endianness

- The target endianness comes from the configuration; multi-byte access respects it.
- `@endian(big)` on a class → all fields are read and written
  big-endian.
- Explicit methods: `x.swap_bytes()`, `x.to_be()`, `x.to_le()`.

### 9.9 DMA and external buffers

- The host grants a buffer as a `READ | WRITE | DEVICE` region; the script
  receives a `ptr u8` and the length.
- The VM **does not touch caches**. Cache maintenance (clean/invalidate) is
  the host's responsibility, through callbacks.
- Any DMA buffer is treated as volatile, with `fence()` before and after.
- Without this, on targets with cache (Cortex-M7), the data read is stale. It
  is a classic bug, and the documentation must name it explicitly.

### 9.10 Revocation and stale pointers

- `blow_revoke` increments the region's generation.
- Any pointer with an old generation produces `E0502` on access, not
  undefined behavior.
- A grant can be given for the duration of a call and withdrawn on return; any
  pointer that escapes further becomes detectable, not dangerous.

### 9.11 The cost of the checks

- Every access through a pointer has a bounds check (region + offset) and an
  alignment check.
- Verification at build eliminates the check when the offset is constant and
  inside the region known at build.
- Loops with a known invariant hoist the check outside the loop.
- `at_unchecked(n)` is the explicit escape hatch, only in `raw`.
- The `mmio_sim` workload in `BENCHMARKS.md` measures exactly this cost.

### 9.12 What we guarantee

| Guarantee | Mechanism |
|---|---|
| no undefined behavior in Blowfish code | every access is validated against a live region; `native` is the declared exception |
| no access outside grants | pointers cannot be forged from integers |
| no dangling pointers | per-region generations |
| C-compatible layout | `@repr(C)` |
| predictable cost | fixed frame, arena without GC, no hidden caching |

---

## 10. Embedding API

🟡 **PROPOSED** — sketch, to be refined during implementation.

```c
#ifndef BLOW_H
#define BLOW_H

#include <stddef.h>
#include <stdint.h>

typedef struct BlowfishVM BlowfishVM;
typedef struct BlowfishValue BlowfishValue;

typedef enum {
    BLOW_OK = 0,
    BLOW_ERR_LOAD,      // lexical, syntax or verification error
    BLOW_ERR_RUNTIME,   // uncaught exception
    BLOW_ERR_LIMIT,     // budget exceeded
    BLOW_ERR_HOST,      // host function failed
    BLOW_ERR_NOMEM
} BlowfishStatus;

typedef struct {
    void *(*alloc)(void *ud, size_t size, size_t align);
    void  (*dealloc)(void *ud, void *ptr, size_t size);
    void   *ud;
    void   *arena;          // fixed buffer; alternative to alloc (MCU)
    size_t  arena_size;
    struct {
        uint64_t max_steps;
        size_t   max_bytes;
        uint32_t deadline_ms;   // 0 = no deadline
        uint16_t max_depth;
    } limits;
} BlowfishConfig;

typedef BlowfishStatus (*BlowfishNativeFn)(
    BlowfishVM *vm, int argc, const BlowfishValue *argv, BlowfishValue *out);

BlowfishVM     *blow_vm_new(const BlowfishConfig *cfg);
void         blow_vm_free(BlowfishVM *vm);
void         blow_vm_reset(BlowfishVM *vm);

BlowfishStatus  blow_register(BlowfishVM *vm, const char *name,
                            BlowfishNativeFn fn, int arity);

BlowfishStatus  blow_run_source(BlowfishVM *vm, const char *src, size_t len,
                              const char *chunkname);
BlowfishStatus  blow_call(BlowfishVM *vm, const char *fn,
                        int argc, const BlowfishValue *argv, BlowfishValue *out);

const BlowfishError *blow_last_error(BlowfishVM *vm);
int          blow_error_json(BlowfishVM *vm, char *buf, size_t cap);

// ── Gills: memory regions granted to the script ────────────────────────
typedef uint32_t BlowfishGrantId;

typedef enum {
    BLOW_PERM_READ   = 1u << 0,
    BLOW_PERM_WRITE  = 1u << 1,
    BLOW_PERM_DEVICE = 1u << 2
} BlowfishPerm;

typedef enum {
    BLOW_ENDIAN_NATIVE,
    BLOW_ENDIAN_BIG,
    BLOW_ENDIAN_LITTLE
} BlowfishEndian;

typedef struct {
    const char  *name;
    void        *base;
    size_t       len;
    uint32_t     perms;      // combination of BlowfishPerm
    BlowfishEndian  endian;
} BlowfishGrant;

BlowfishGrantId blow_grant(BlowfishVM *vm, const BlowfishGrant *g);
void         blow_revoke(BlowfishVM *vm, BlowfishGrantId id);

// Zero-copy views over granted memory
BlowfishStatus blow_make_slice(BlowfishVM *vm, BlowfishGrantId id,
                             size_t offset, size_t count, BlowfishValue *out);
BlowfishStatus blow_ptr_resolve(BlowfishVM *vm, BlowfishValue v,
                              void **addr, size_t *len);

// ── Output: sink injected by the host (a BlowfishConfig field) ────────────
typedef struct {
    void (*write)(void *ud, const char *s, size_t len);
    bool (*format_float)(double v, char *buf, size_t cap);
    void *ud;
} BlowfishOutput;

// Introspection: what the script can do, without guessing
typedef struct {
    const char   *name;
    int           arity;
    const char   *signature;   // "func gpio_write(pin: u8, val: u8)"
} BlowfishFnInfo;

int          blow_list_functions(BlowfishVM *vm, BlowfishFnInfo *out, int max);
int          blow_list_globals(BlowfishVM *vm, BlowfishFnInfo *out, int max);

#endif
```

Contract rules:

- The VM never calls `abort`, never writes to stdout, never opens
  files.
- No function allocates without going through `BlowfishConfig`.
- All functions return `BlowfishStatus`; none returns values through C
  exceptions.
- `blow_last_error` returns a pointer valid until the next call on the VM.
- A script cannot forge pointers from integers. The only source of external
  memory is `blow_grant`; without grants, the script touches nothing outside
  the VM.

---

## 11. Conformance

🟡 **PROPOSED**

Executable test suites, with no dependencies:

```
tests/lang/001-arithmetic.x
tests/lang/001-arithmetic.expect
tests/lang/002-enums.x
tests/lang/002-enums.expect
tests/errors/E0203-add-mixed.x
tests/errors/E0203-add-mixed.expect   # contains "E0203"
```

Convention: the `//! expect: <text>` lines in `.x` describe the expected
output, so that the test and the example are the same artifact. An `.expect`
file can contain either output or an error code.

The same files can be given as context to a model, so that it learns the
language from verified examples, not from guesses.

---

## 12. Decision log

| # | Decision | Status | Reason |
|---|---|---|---|
| 001 | Language name: **Blowfish**, binary `blow` | ✅ | renamed from Neura (decision 091); name risks consciously accepted |
| 002 | Embedded scripting language, implemented in **C11** | ✅ | project requirement |
| 003 | ~~Tree-walking interpreter in v0.1~~ | ↩ | superseded by decision 021 |
| 004 | Memory through an **arena**, no GC in v0.1 | ✅ | determinism, feasibility on MCU |
| 005 | **C-style syntax with braces** | ✅ | familiarity, simple parser |
| 006 | **C + Rust + Go + PHP in layers** | ✅ | each parent authoritative on a single layer |
| 007 | **Enums in two forms** + exhaustive `match` | ✅ | C-compatible + zero-cost sum types |
| 008 | ~~`struct` + `impl`~~ | ↩ | superseded by 033 |
| 009 | **Two profiles**, MCU as reference | ✅ | the MCU constraint forces good decisions |
| 010 | Optional typing, checked at load | ✅ | errors on device, not in the control loop |
| 011 | Exceptions in the script, **status codes at the FFI** | ✅ | different layers, different parents |
| 012 | ~~`let` immutable, `var` mutable~~ | ↩ | superseded by 034 |
| 013 | No zero values; mandatory initialization | ✅ | zero values are a footgun |
| 014 | Separate `list` and `map` | ✅ | PHP's array is the biggest source of bugs in PHP |
| 015 | Operator precedence **following Rust** | ✅ | avoids the C `a & b == c` trap |
| 016 | No implicit conversions, no truthiness | ✅ | determinism, generatable code |
| 017 | ~~Mandatory semicolon~~ | ↩ | superseded by 038 |
| 018 | Integer overflow **detected**, explicit wraparound | ✅ | silent bugs on embedded are the most expensive |
| 019 | `map` ordered by insertion | ✅ | from PHP; determinism on iteration |
| 020 | Canonical, mandatory `cube fmt` | ⏸ | from Go; implemented after the parser |
| 021 | Backend: **bytecode compiled on the host**, VM on the device | ✅ | supersedes 003; allows a runner without a parser |
| 022 | Runner without lexer/parser (`BLOW_PROFILE_RUNNER`) | ✅ | flash saved, reduced attack surface |
| 023 | Pointer arithmetic + arbitrary access **inside granted regions** | ✅ | hardware requirement; security through capabilities |
| 024 | Dereference only in `raw` | ✅ | audit surface: `grep -n 'raw {'` |
| 025 | `raw` **does not** disable checks | ✅ | otherwise we reintroduce UB |
| 026 | C bitfields forbidden; methods on integers with folding | ✅ | defined layout, zero cost |
| 027 | The memory subsystem is called **Gills** (formerly Neuron) | ✅ | renamed together with the language, decision 091 |
| 028 | The optimization pipeline is called **Convolutions** | ✅ | product decision; pass = filter |
| 029 | Packages are called **cubes**, the tool `cube` | ✅ | Cargo analogue; short CLI |
| 030 | No build scripts in cubes | ✅ | supply chain |
| 031 | Measure before optimizing | ✅ | `BENCHMARKS.md` |
| 032 | `func` is the only word for functions | ✅ | no synonyms; a single canonical form |
| 033 | `class` replaces `struct` + `impl`; methods live in the class body | ✅ | one construct less |
| 034 | `val` / `var`; `mut fn` removed | ✅ | mutation depends on the binding, not on the signature |
| 035 | `raw` replaces `unsafe` | ✅ | the name says what it does |
| 036 | No `&` and `*`; `ref x`, `p.read()`, `p.write(v)` | ✅ | no symbol noise |
| 037 | Instantiation with named arguments: `Point(x: 1)` | ✅ | removes the `if x { }` ambiguity |
| 038 | No semicolon; newline terminates the statement | ✅ | reverts decision 017; readability |
| 039 | `nil` alone; `null` removed | ✅ | one concept, not two |
| 040 | `spawn` / `await`: cooperative tasks, deterministic scheduler | ✅ | differentiator, MCU-compatible |
| 041 | `spawn` is implemented in v0.2, the syntax is reserved now | ✅ | we do not break the language later |
| 042 | Map literals with identifier keys: `{ key: v }` | ✅ | readability, no needless quotes |
| 043 | Dot access on maps; method names are reserved | ✅ | ergonomics without runtime ambiguity |
| 044 | No `Collection` type; the map is the collection | ✅ | a single name per construct |
| 045 | `clear()` / `values()` / `entries()` instead of `destroy()` / `all()` | ✅ | names that do not lie |
| 046 | Explicit `to_map()` on classes, no implicit collection behavior | ✅ | preserves field checking |
| 047 | `??=` replaces PHP's auto-vivification | ✅ | convenience without magic |
| 048 | `list.grid(dims, v)` for N-dimensional matrices | ✅ | independent dimensions, no aliasing |
| 049 | Fat 8-byte pointers `(region, generation, offset)` | ✅ | the only verifiable form without UB |
| 050 | `ref` and `ptr`: same representation, different checking | ✅ | zero cost internally, safety externally |
| 051 | `slice T` for zero-copy external buffers | ✅ | bounds on the length, not on the region |
| 052 | `volatile` as a type modifier | ✅ | scalar registers without a dedicated class |
| 053 | `print` / `write` / `str` with an injected sink; `E0502` without a sink | ✅ | no implicit I/O |
| 054 | `echo` rejected | ✅ | duplicate with weaker semantics |
| 055 | Module paths with `::` | ✅ | distinct from dot access |
| 056 | Module = file, no `mod` keyword | ✅ | less configuration |
| 057 | `fn` accepted as an alias for `func`; `cube fmt` emits `func` | ✅ | explicit requirement, single canonical form on output |
| 058 | `use path::*` allowed, with conflict rules | 🟡 | convenience; to be avoided in cubes |
| 059 | The source file extension is `.x` | ✅ | product decision, frozen |
| 060 | `thread` = real parallelism, separate from `spawn` | ✅ | `spawn` remains cooperative and deterministic |
| 061 | Programs with `thread` are non-deterministic; `--deterministic` rejects them | ✅ | determinism becomes conditional, not eliminated |
| 062 | `ref` and `ptr` do not cross the thread boundary | ✅ | without a borrow checker, the only solid guarantee |
| 063 | Shared state only through `Shared`, `atom` and channels | ✅ | race-free by construction |
| 064 | `thread` only on targets with threads; single-core → `E0803` | ✅ | no fallback with different semantics |
| 065 | `channel` bounded FIFO, the main primitive between threads | ✅ | determinism with a single consumer |
| 066 | `send` on full and `recv` on empty suspend, do not lose and do not burn CPU | ✅ | predictable backpressure |
| 067 | Deadlock between threads is bounded by the host's `deadline_ms` | ✅ | safety net on device |
| 068 | `select` postponed and marked non-deterministic | ⏸ | added only if the need arises |
| 069 | `repeat { } until cond` with the test at the end | ✅ | the body runs at least once |
| 070 | `foreach` rejected; `for x in ...` covers iteration | ✅ | a single canonical form |
| 071 | The inverted form `until cond { } repeat` rejected | ✅ | no extra power, just confusion |
| 072 | `wait until cond` as cooperative waiting | ✅ | suspends the task without busy-waiting |
| 073 | Labels on loops postponed | ⏸ | added only if the real need arises |
| 074 | `native c { }` + `extern func` for inline C code | ✅ | reuse of vendor drivers, performance |
| 075 | `native` requires an explicit capability and a signature in the registry | ✅ | native code = arbitrary execution |
| 076 | `--deterministic` rejects `native` | ✅ | C cannot be deterministic by construction |
| 077 | ISRs allowed in `native c`, without a callback into the VM | ✅ | the VM is not reentrant |
| 078 | Mark-sweep GC on host, arena on MCU | ✅ | servers cannot live with a resettable arena |
| 079 | I/O reactor integrated into the scheduler | ✅ | thousands of connections on one thread |
| 080 | Interfaces with explicit dispatch, no state inheritance | ✅ | polymorphism without reintroducing OOP |
| 081 | The standard library as separate cubes | ✅ | the core stays small |
| 082 | `Shared` only values without heap references | ✅ | separate heaps per thread |
| 083 | Channels copy containers into the destination's heap | ✅ | no pointers between heaps |
| 084 | Implementation phases v0.1–v0.5 | ✅ | clear order, no unlimited scope |
| 085 | Ranges `..` / `..=`, without `step` | ✅ | enough for loops |
| 086 | `yield()` remains a builtin function | ✅ | it does not need an object |
| 087 | Cancellation happens at the next suspension point | ✅ | cooperative by design |
| 088 | Grants live as long as the VM; explicit revocation | ✅ | simple and predictable |
| 089 | `[stack]` in `cube.toml` for the workspace | ✅ | fewer files |
| 090 | Fields have the class's visibility; no per-field `pub` | ✅ | less configuration in v0.1 |
| 091 | Rename **Neura → Blowfish**; **Neuron → Gills**; C prefix `blow_` / `Blowfish*` | ✅ | product decision; the documents keep the trace of the rename |

---

## 13. Open questions

Only those that do not block implementation. The resolved ones have entered the
decision log.

### 13.1 Before the first release

1. **Bytecode signing:** algorithm and key format.
2. **Registry name:** `Lattice` or something else.
3. **Namespace for cubes:** flat or with scope.
4. **The `threads` capability:** separate in `cube.toml` or implicit on `host`.

### 13.2 At implementation

5. **`BlowfishValue`:** 24-byte tag in v0.1, including string and slice
   views; NaN-boxing only on host.
6. **Gills regions:** at most 8 on the MCU.
7. **Tasks on the MCU:** 4 by default.
8. **Threads on the host:** 64 by default; fixed or configurable stack.
9. **Locks:** non-recursive (recommended) or recursive.
10. **`atom` on 32 bits:** support for 64-bit values too?
11. **`channel`:** `any` in v0.1; `channel of T` when generics arrive.
12. **`map` on the MCU:** fixed capacity by default.
13. **GC budget:** default `gc_budget_us` on the host.

### 13.3 Postponed

14. Cargo-style features.
15. Loop labels.
16. `select`, marked non-deterministic.
17. `wait until ... timeout`.
18. `cube doc`.

---

## 14. Cubes

✅ **DECIDED** — the package system is called **cubes**; the build tool is
called `cube`.

### 14.1 Vocabulary

| Term | Cargo | Blowfish |
|---|---|---|
| package | crate | **cube** |
| manifest | `Cargo.toml` | **`cube.toml`** |
| lockfile | `Cargo.lock` | **`cubes.lock`** |
| registry | crates.io | **Lattice** |
| workspace | workspace | **stack** |
| build unit | target | **profile** (`mcu`, `host`) |
| tool | `cargo` | **`cube`** |

### 14.2 Structure of a cube

```
gpio/
├── cube.toml
├── src/
│   ├── lib.x        # the cube's public API
│   └── main.x       # executable, optional
├── tests/
└── examples/
```

### 14.3 Manifest

```toml
[cube]
name        = "gpio"
version     = "0.3.1"
edition     = "2026"
description = "GPIO access for Cortex-M via host grants"
profiles    = ["mcu", "host"]

[capabilities]
requires = ["gpio.read", "gpio.write"]

[limits]
flash_max = "4KiB"
ram_max   = "512B"

[native]
enabled = true

[dependencies]
hal = "1.2"

[targets.cortex-m0]
no_float = true
```

### 14.4 What we do differently from Cargo

| Difference | Reason |
|---|---|
| the profile is the center, not a flag | the MCU is the normal case; the resolver refuses an incompatible cube **before** compilation |
| native `cube size` | bytecode and RAM report per cube, for budgeted flash |
| `cube audit` | the capabilities of the whole tree, with a diff on upgrade |
| no build scripts | arbitrary code at build time is the biggest supply chain hole |
| reproducible build + signed bytecode | `cubes.lock` also pins the bytecode hash |
| `cube vendor` | offline build, mandatory for embedded |

### 14.5 CLI

| Command | What it does |
|---|---|
| `cube new <name>` | new cube |
| `cube add <cube>` | adds a dependency |
| `cube build` | compiles to bytecode (runs Convolutions) |
| `cube size` | flash/RAM report per cube |
| `cube audit` | capabilities required by the tree |
| `cube test` | runs `tests/` |
| `cube bench` | runs the suite from `BENCHMARKS.md` |
| `cube fmt` | canonical formatting |
| `cube vendor` | offline copy of the dependencies, with checksum |
| `cube publish` | publishes to Lattice |
| `blow run` | runs a `.neb` on the VM (host or device) |

### 14.6 Rules

- A cube declares the profiles it supports. The resolver rejects a tree that
  contains a cube incompatible with the requested profile, before compilation.
- `no_float` and the flash/RAM limits propagate downwards through the tree.
- No executable code at build time. The build steps are declared in the manifest.
- `cubes.lock` pins the version, the checksum and the hash of the resulting bytecode.
  Two builds from the same lock produce identical bytecode.
- The bytecode can be signed; the device verifies the signature at load.
- An upgrade that adds a new capability is shown explicitly by
  `cube audit`. There is no silent privilege upgrade.

### 14.7 Postponed

- Cargo-style combinator features. v0.1 has only `profiles`.
- Private / self-hosted registry.
- `cube doc`.

### 14.8 Standard library

The standard library is not part of the language. It is a set of official cubes,
each with its own capabilities, audited like any other cube.

| Cube | What it offers | Capabilities required |
|---|---|---|
| `core` | strings, math, JSON, basic time | — |
| `net` | TCP, UDP, addresses | `net.listen`, `net.connect` |
| `http` | HTTP/1.1 server and client | `net.listen`, `net.connect` |
| `ws` | WebSocket | `net.listen`, `net.connect` |
| `fs` | files and directories | `fs.read`, `fs.write` |
| `gfx` | window, surfaces, input | `gfx.window` |
| `audio` | playback and capture | `audio.out`, `audio.in` |
| `crypto` | hash, HMAC, RNG | `crypto.rng` |
| `hal` | GPIO, UART, I2C, SPI, ADC | `gpio.*`, `uart.*`, `i2c.*`, `spi.*` |

Rules:

- Each official cube is versioned separately and can be excluded from the build.
- A script that does not import `net` has no network capability.
- `cube audit` shows exactly the capabilities required by the tree.
- Official cubes contain `native` only where it is impossible otherwise, and
  those are marked distinctly in the audit.

### 14.9 What "no limits" means

The language has no artificial limits: you can write servers, clients, games and
utilities. What it does not do is stuff networking, graphics and the filesystem
into the core.

- **The core**: types, control, functions, classes, enums, interfaces, collections,
  tasks, threads, pointers, `native`.
- **The ecosystem**: everything else, as cubes with capabilities.

The practical consequence: the same language runs on a Cortex-M0 and on a server,
without separate dialects. The difference is what cubes you have in `cube.toml`,
not what syntax you use.

## 15. Native

✅ **DECIDED** — the language allows native C code, explicitly isolated.

### 15.1 Motivation

- Reusing vendor drivers, which already exist in C.
- Performance-critical code: CRC, cryptography, DSP filters.
- ISRs and startup stay in C, where they belong.
- An existing project can adopt Blowfish without rewriting what works.

### 15.2 Syntax

```blow
native c {
    #include <stdint.h>
    #include <stddef.h>

    uint32_t crc32(const uint8_t *p, size_t n) {
        uint32_t crc = 0xFFFFFFFFu;
        for (size_t i = 0; i < n; ++i) {
            crc ^= p[i];
            for (int k = 0; k < 8; ++k) {
                crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
            }
        }
        return ~crc;
    }
}

extern func crc32(data: slice u8): u32

func main() {
    val frame = uart.scratch()
    print("crc:", crc32(frame))
}
```

Grammar:

```ebnf
nativeDecl ::= "native" "c" block_c
```

`block_c` is **C text captured verbatim**, not tokenized by the Blowfish lexer.

Lexing rule: after `native c {`, the lexer enters raw mode and counts the
braces, ignoring those inside `"..."`, `'...'`, `//` and `/* */`.
It returns to Blowfish mode after the corresponding closing brace. `native`
blocks do not nest.

Being real C, the preprocessor works inside the block. This does not
contaminate the language: `#if defined(BLOW_TARGET_CORTEX_M0)` is a local
decision of the native code.

**v0 status:** `blow build` extracts blocks verbatim into `<out>.native.c`.
With `--link`, it generates a C bridge for primitive, string and slice
parameter `extern` signatures,
includes the native source in the bridge translation unit and links with
`--no-undefined`, then builds `<out>.native.so`. Conflicting signatures fail as
`E0903` and missing symbols as `E0902`, pointing at the `extern` declaration.
`blow run`/`blow-runner` load the sidecar next to the `.neb`; without `--link`,
an `extern func` still lowers to a host call and a missing symbol is a runtime
error.

### 15.3 `extern func`

Declares a C symbol with Blowfish types. It has no body; the symbol is resolved at
link time, either from `native c` or from the functions registered by the host.

```ebnf
externDecl ::= "extern" "func" IDENT "(" [ params ] ")" [ ":" type ]
```

- Types are checked at build against the generated signature.
- Unresolved symbol → `E0902`.
- Incompatible signature → `E0903`.

### 15.4 Type mapping

| Blowfish | C |
|---|---|
| `u8` … `u64` | `uint8_t` … `uint64_t` |
| `i8` … `i64` | `int8_t` … `int64_t` |
| `f32`, `f64` | `float`, `double` |
| `bool` | `bool` |
| `string` | `const char *`, `size_t` |
| `slice T` | `BlowSlice` (v0); `const T *`, `size_t` is the target |
| `ptr T` | `BlowSlice` (v0); `T *` is the target |
| `@repr(C) class` | pointer to the equivalent struct |
| `void` | `void` |

In the v0 ABI, `slice T` and `ptr T` arguments and results are exchanged as a
`BlowSlice` (`data`, `len`, `perms`). `len` is always a byte count on the C
side; on the Blow side a numeric `T` carries its element kind and a class `T`
carries a fixed field layout, so `len()`, `read(i)` and `write(i, obj)` use
elements. A returned slice is copied into VM memory during the call and must
contain a whole number of elements; the native pointer is never stored. A
class `T` must have fixed-width numeric/bool fields or nested fixed-layout
classes in declaration order; list/map elements are not part of the C ABI.
`string` elements are an array of C string pointers, copied into VM-owned
strings during the call. A `@repr(C) class` is passed as a pointer to the C
layout.

### 15.5 Pointer lifetime

- C **is not allowed** to keep pointers to values from the arena after
  return. The arena is reset, and the pointer becomes stale.
- Pointers to regions granted by the host are stable for the duration of the grant and
  can be kept as long as the grant is alive.
- `slice` and `string` receive pointer + length; C is not allowed to write into
  them unless the type declares the intent (`mut` parameter).
- A returned `slice`/`ptr` is valid only for the duration of the native call;
  the VM copies the bytes before returning to the script.

### 15.6 Errors

Exceptions do not cross the C boundary. Native functions return values or a status;
the VM turns the status into an exception only if the script explicitly asks.

### 15.7 Capabilities and audit

- A cube with `native` must declare `[native] enabled = true` in
  `cube.toml`. Without that → `E0901`.
- `cube audit` marks native cubes visibly, separately from hardware
  capabilities.
- The registry rejects unsigned native cubes.

### 15.8 Determinism

The `--deterministic` build rejects `native`. C code can do anything, so it
cannot be deterministic by construction.

### 15.9 ISRs

A `native c` block can define interrupt handlers. They **cannot call
back into the VM**: the VM is not reentrant and it is not safe to run it from
an interrupt context.

### 15.10 Build

`cube build`:

1. extracts each `native c` block into a generated `.c` file;
2. compiles with the target toolchain, using the flags from the profile;
3. links into the host binary or the device image;
4. records the compiler, the version and the flags in `cubes.lock`, for a
   reproducible build.

### 15.11 What is lost

| Guarantee | With `native` |
|---|---|
| no undefined behavior | ❌ the C code can do anything |
| determinism | ❌ |
| sandbox | ❌ runs with the host's privileges |
| portability across targets | ❌ recompiled per target |
| capability audit | ✅, but it must be declared and signed |

That is why `native` is an escape hatch, just like `raw`: explicit, searchable with
`grep -n native` and impossible to use by accident.

## 16. Glossary

- **Arena** — a memory area from which allocation is linear, with no individual
  free; it is reset as a whole.
- **Binding** — the name bound to a value in a scope.
- **Chunk** — a unit of source loaded into the VM (file, string, buffer).
- **Host** — the C application that embeds the VM.
- **Profile** — a set of capabilities and build constraints (MCU / HOST).
- **Span** — the position in the source: line, column, offset, length.
- **Tagged union** — a value that has a discriminant and a variable payload,
  with a statically known layout.
- **Bytecode** — the executable representation produced by `cube build`, stored
  in `.neb`; immutable at runtime.
- **Chunk** — a compiled function: code, constant pool, frame size.
- **Convolutions** — the optimization pipeline; each pass is a
  **filter**.
- **Cube** — a distribution unit of Blowfish code (package).
- **Filter** — an individual pass in Convolutions.
- **Grant** — a region of memory granted to the script by the host, with
  permissions, endianness and generation.
- **Lattice** — the cube registry.
- **Membrane** — the trust boundary between host and script.
- **Gills** — the memory subsystem: arena, grants, pointers, revocation.
- **Pulse** — the unit of execution budget (steps, time, memory).
- **Runner** — the VM build without a lexer and parser; runs `.neb` on the device.
- **Stack** — a set of cubes compiled together (workspace).
- **Task** — a cooperative unit of execution, started with `spawn`.
- **await** — suspending the current task until another task finishes.
- **Scheduler** — the deterministic FIFO queue that decides which task runs.
- **channel** — a fixed-capacity FIFO queue, used identically between tasks
  and between threads; `send` on full and `recv` on empty suspend.
- **raw** — the block in which access to raw memory is allowed; the checks
  remain active.
- **slice** — a zero-copy view `(pointer, length)` over granted memory;
  the bounds check uses the length, not the region.
- **sink** — an output callback injected by the host; without it, `print`
  produces `E0502`.
- **module** — an `.x` file; the path `net::tcp` corresponds to `src/net/tcp.x`.
- **glob import** — `use module::*`; it brings in only `pub` names, and conflicts
  between two globs are a build error.
- **thread** — a real thread of execution, started with `thread`; parallel, non-deterministic.
- **join** — waiting for a thread to finish and taking its result or its
  exception.
- **move** — transferring a value between threads; the sender can no longer use it.
- **Shared** — a shared state cell; access is exclusively through `lock`.
- **atom** — an atomic value with explicit ordering (`relaxed`, `acquire`,
  `release`, `acqrel`, `seqcst`).
- **repeat / until** — a loop with the test at the end; the body runs at least
  once, then repeats as long as the condition is false.
- **wait until** — cooperative suspension of the task until an expression
  becomes true; it is not a loop and does not burn CPU.
- **native** — a block of C code compiled at build time and linked into the host;
  an escape hatch for UB and arbitrary execution.
- **extern** — a Blowfish declaration of a C symbol, without a body, resolved at
  link time.

---

## 17. Implementation phases

| Phase | Content | Result |
|---|---|---|
| **v0.1** | lexer, parser, verification, lowering, bytecode, VM, arena, errors | the language runs |
| **v0.2** | `spawn`, channels, `thread`, `Shared`, `atom`, interfaces | concurrency and polymorphism |
| **v0.3** | GC on the host, I/O reactor, `net`, `http`, `ws` | servers |
| **v0.4** | `gfx`, `audio`, `time`, input | 2D games |
| **v0.5** | full `native c`, `--deterministic`, profiling, `cube fmt` | adoption in real projects |

Phase rules:

- A phase does not start before the previous one has green conformance tests.
- The syntax is reserved from v0.1, even if execution comes later. A program
  that uses a function from a future phase gives a clear build error, not a
  syntax one.
- The MCU profile remains the reference: any new feature must have an answer
  for single-core, either an implementation or an explicit `E0803`.

The gaps compared to Rust, Zig and Go, with their priority, are in
[`COMPARISON.md`](./COMPARISON.md). The first five (generics, `defer`, pattern
guards, lazy iterators, cancellation tree) land in v0.2–v0.3.
