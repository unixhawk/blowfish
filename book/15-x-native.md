# 15. Native code and AOT

The VM is portable and instrumented, but it is still an interpreter. X’s AOT
backend removes the VM for a subset of the language: it emits C99, compiles it
with the host `cc`, and produces a native executable.

This chapter explains what the backend supports, how it lowers constructs, and
where the boundary is.

## 15.1 Why C99 first?

A direct x86-64/ARM backend needs instruction selection, register allocation,
calling conventions, object emission and a linker. A C99 backend delegates all
of that to a mature compiler:

- portability across CPUs;
- optimization (`-O2`);
- ABI correctness;
- inline assembly and `volatile` when needed;
- easier debugging with standard tools.

The generated C is the IR. It is readable, inspectable and compilable anywhere.

## 15.2 Commands

```sh
blow aot program.x program.c      # emit C99
blow aot --exe program.x app      # emit C and compile with cc
./app
```

`BLOW_CC` selects the compiler executable. `--exe` uses `cc -std=c11 -O2`.

## 15.3 What the AOT core supports

Values:

- `i8`…`i64`, `u8`…`u64`, `usize`, `f32`/`f64`, `bool`, `string`;
- lists of primitive or string elements;
- classes with primitive/string fields;
- simple enums and payload enums with one primitive/string payload;
- interfaces with primitive/string methods and tag-based dispatch;
- string `throw`/`try`/`catch` with nested handler unwinding;
- string-keyed maps with one homogeneous value type;
- function values and closures with scalar/string captures;
- `extern func` declarations and `native c` blocks;
- atomics with int/float/bool payloads and explicit orderings;
- POSIX threads with typed arguments, result values and `join`;
- bounded channels with blocking send/recv, close and dynamic payloads;
- `Shared` mutex cells with get/set/add/lock;
- synchronous `spawn`/`await` tasks with cached results;

Statements/expressions:

- locals (`val`/`var`/`const`), assignment;
- arithmetic, comparison, bitwise, short-circuit logic;
- `if`/`else`, `while`, `for i in a..b`, `repeat … until`;
- `break`, `continue`, `return`;
- `match` on primitive literals, simple variants and payload variants;
- interface parameters, returns, locals and method calls;
- named functions, recursion, methods;
- `print`, `len`, `str`, string concatenation/equality.

The backend emits a small C runtime for lists and strings:

```c
typedef struct { void *data; size_t len, cap, esz; } AotList;
```

List literals allocate, `push` grows, indexing casts to the element type, and
`for` iterates by index.

## 15.4 Classes

A class becomes a C struct:

```c
typedef struct cls0 { int64_t f0; int64_t f1; } cls0;
```

- constructors become compound literals with designated fields;
- field access becomes `obj.fN` or `self->fN`;
- methods become static functions taking `clsN *self`;
- method calls pass the receiver by address;
- nested classes are not supported in AOT yet;
- there is no inheritance (the language has none).

## 15.5 Enums

A simple enum becomes an integer:

```c
enum Color { Red, Green, Blue };
```

The AOT backend assigns tags and lowers `Color.Green` to an integer. `match`
becomes an if/else chain.

A payload enum becomes a tagged value with one payload slot per kind:

```c
typedef struct { int64_t tag; int64_t i; double f; const char *s; } AotEnumVal;
```

`Event.Tick(21)` lowers to a compound literal with `.tag` and `.i`;
`Event.Message("x")` uses `.s`. A payload variant pattern checks `.tag` and
binds the slot to a local. AOT supports one primitive/string payload per
variant; class and nested-enum payloads are rejected.

```x
enum Event {
    Tick(i64)
    Message(string)
    Stop
}

func score(e: Event): i64 {
    match e {
        Tick(n) { return n * 2 }
        Message(s) { return len(s) }
        Stop { return -1 }
    }
    return 0
}

print(score(Event.Tick(21)))
print(score(Event.Message("hello")))
```

Output:

```text
42
5
```

## 15.6 Interfaces and dynamic dispatch

An interface value carries a tag and one concrete class value:

```c
typedef struct {
    int64_t tag;
    union { cls0 c0; cls1 c1; } u;
} AotIfaceVal;
```

A class-to-interface conversion copies the class into the union and sets its tag.
An interface method call becomes a generated dispatch function:

```c
static int64_t if0m0(AotIfaceVal *self) {
    switch (self->tag) {
    case 1: return m0(&self->u.c0);
    case 2: return m0(&self->u.c1);
    default: return 0;
    }
}
```

This keeps interface values safe to assign and return by value. The limits are
deliberate: interface methods take and return primitives or strings; the receiver
must be a local; class fields cannot have interface type; there is no cast from an
interface back to a concrete class.

## 15.7 Exceptions

AOT exceptions use a handler stack and `setjmp`/`longjmp`:

```c
typedef struct AotTryFrame {
    jmp_buf env;
    struct AotTryFrame *prev;
} AotTryFrame;

static AotTryFrame *aot_try_top;

static void aot_throw(const char *message) {
    aot_error_value = message;
    if (aot_try_top) longjmp(aot_try_top->env, 1);
    fprintf(stderr, "uncaught: %s\n", message);
    exit(1);
}
```

A `try` frame links to the previous handler. `throw` jumps to the innermost
frame; `catch` binds the string. Nested handlers work. `return`, `break` and
`continue` reset the handler pointer before leaving the protected region, so a
later throw cannot jump into a frame that no longer exists.

AOT supports string exception values only. Non-string throws are rejected with
`E0400`. There are no destructors; strings and lists allocated before a throw are
not freed, which is consistent with the rest of the AOT ownership model.

## 15.8 Maps

AOT maps are insertion-ordered arrays of string keys plus byte-copied values.
A map variable is a pointer to a shared header:

```c
typedef struct {
    int tag; int64_t i; bool b; const char *s;
} AotKey;

typedef struct {
    AotKey *keys;
    void *vals;
    size_t len, cap, vsz;
} AotMap;
```

`AotMap *` handles alias like VM maps, so assigning a map and mutating through
one name is visible through the other.

Every map has one homogeneous value type: integer, float, bool or string. Keys can
be strings, integers or booleans, and a map literal infers both key and value
types. Index reads and writes accept expressions of the key type;
`len(m)`, `m.has(k)`, `m.delete(k)`, `m.keys()`, `m.values()` and
`for k, v in m` are supported. Lookup uses a power-of-two open-addressed
key index; keys/values stay in insertion order.
A missing key reads as the zero value (`0`, `0.0`, `false`, `NULL`), which is the
AOT stand-in for `nil`. Explicit type names of the form `Map_<key>_<value>`
(for example `Map_i64_string`, `Map_string_i64`, `Map_bool_string`) make maps
usable as function parameters, returns, locals and class fields.

## 15.9 Function values and closures

A function value is a signature tag, a code pointer and up to eight inline
captures:

```c
typedef struct AotFn {
    int64_t sig;
    void (*fn)(void);
    int64_t ci[8];
    double cf[8];
    const char *cs[8];
    void *cp[8];
    struct AotFn *af[8];
} AotFn;
```

AOT has no function-type syntax, so it reserves type names such as
`Fn_i64_i64` and `Fn_string_string`. The VM treats these as opaque `any`-like
types; only AOT gives them static meaning. Lambdas require an explicit return
type and are called through a per-signature invoke helper that checks the tag at
run time. Closures capture scalars/strings by value, lists/maps by handle alias,
classes/interfaces as arena snapshot copies, and function values by boxed copy.
Nested lambdas propagate outer captures transitively. Function-valued class
fields remain rejected.

## 15.10 FFI

`extern func` declares a C function; `native c` embeds raw C in the generated
translation unit:

```x
native c {
int32_t aot_add(int32_t a, int32_t b) {
    return a + b;
}
}

extern func aot_add(a: i32, b: i32): i32

print(aot_add(20, 22))
```

AOT emits an exact-width prototype (`int32_t`, `size_t`, `double`, `bool`,
`const char *`) and then the raw block. Calls use the C ABI directly. There is no
extra signature validation beyond what `cc` performs, so mismatched declarations
are a link/compile error, not an AOT diagnostic. `extern` parameters and returns
are limited to primitive and string types.

## 15.11 Atomics

`atom(value)` allocates a C11 atomic cell from the arena:

```c
typedef struct { _Atomic int64_t v; } AotAtomI64;
typedef struct { _Atomic double v; } AotAtomF64;
typedef struct { _Atomic bool v; } AotAtomBool;
```

`load(order)` and `store(value, order)` accept `relaxed`, `acquire`, `release`
and `seqcst`, mapped to the corresponding `memory_order_*` constants. Atoms are
available now; the first concurrency slice is complete (tasks are synchronous).

## 15.12 Threads

`thread f(args)` starts a POSIX thread for a named function:

```x
func add(a: i64, b: i64): i64 = a + b

val t = thread add(20, 22)
print(t.join())
```

AOT emits a typed wrapper per function, boxes primitive/string arguments into
`AotDyn` values, unboxes them inside the wrapper, and stores the result on an
arena-allocated `AotThread`. `join()` calls `pthread_join` once, caches the
result, and unboxes it to the function's return type. Arguments and results are
limited to primitive and string values; `void` is allowed. Exceptions are not
propagated across threads yet. The arena is mutex-protected, and a thread
registry joins any still-running threads before the arena is destroyed at exit.

## 15.13 Channels

`channel(cap)` allocates a bounded FIFO with a mutex and two condition
variables:

```x
val ch = channel(2)
ch.send(10)
print(ch.recv())
ch.close()
```

`send` blocks while the buffer is full; `recv` blocks while it is empty. Values
travel as `AotDyn` boxed primitives/strings/channels, and `recv` returns a
dynamic value that can be printed, passed to a typed context, or used in a
binary expression with a concrete numeric operand. `close` rejects further
sends and wakes receivers; draining a closed channel returns `nil`.

The AOT `select(cases, [timeout])` subset supports receive cases, `{ch: c}`,
`{default: true}` and timeout/default semantics. It returns an `AotSelect` value
with `r[0]` (index), `r[1]` (dynamic value), `r != nil`; send cases are rejected.

## 15.14 Shared

`Shared(value)` is a mutex-protected `AotDyn` cell:

```x
val counter = Shared(0)
counter.add(1)
print(counter.get())
```

- `get()` locks, copies the dynamic value, unlocks;
- `set(v)` replaces it;
- `add(n)` adds int+int or float+float and throws on type mismatch;
- `lock(f)` holds the mutex while a `(T)->T` callback runs, stores the result,
  and unlocks on both normal return and a thrown exception via `setjmp`;
- `Shared` values are primitive/string/channel/shared handles; class deep-copy
  rules are not implemented in AOT yet.

## 15.15 Tasks

`spawn f(args)` creates a suspended task; `await` runs it once and caches its
result:

```x
func work(x: i64): i64 = x * 2

val t = spawn work(5)
print(t.await())
```

AOT generates a `tkN` wrapper that unboxes arguments, calls the function and
stores the boxed result in an `AotTask`. The first `await` runs the wrapper; the
second returns the cached value. Tasks are synchronous and non-preemptive in
this slice: there is no `yield`, no interleaving and no scheduler.

## 15.16 Strings and lists

Strings are `const char *`. Concatenation and `str()` allocate from the generated
arena. The arena is destroyed at process exit; there is no per-value `free`.

A local string variable that is only ever used by `s = s + expr`, `len(s)`,
`print(...)` and `str(...)` is promoted to an `AotBuf` with a growable capacity;
the self-concatenation appends in place. If the variable can alias, escape to
another binding, or be used in any other expression, the optimization is
disabled and normal immutable concatenation is used.

Lists are a pointer to a generic array header (`AotList *`), so assignment and
parameter passing alias the same list, matching the VM. Literals, `push`,
indexing, assignment, `len` and `for` are supported. A list must have one element
type; mixed or empty literals are rejected. Growth allocates a new arena block
and copies the old buffer; the old block is reclaimed only at exit.

## 15.17 Unsupported constructs

The AOT backend reports `E0400` for:

- inheritance (it does not exist in X);
- interface fields, non-local interface receivers, class/interface casts;
- payload enums with class or multi-value payloads;
- non-string throw values;
- nested maps, unannotated map boundary types;
- function-valued class fields, function types in list/map/class signatures;
- select send cases and rotating fairness;
- `any`-heavy dynamic code;
- device classes, pointers, slices;
- nested classes, string slices.

The VM supports these; AOT is a subset. The book is explicit: a feature that
works in `.neb` may not work in AOT.

## 15.18 Limits and ownership

The generated C uses one arena for strings, lists, maps and closure captures,
and destroys it at exit. There is no per-value free, so a long-running process
would keep growing until exit. Reference counting or a real GC is future work.

Classes are value structs, not reference-counted objects. A list of classes is
not supported yet; a class containing a list is not supported.

Functions containing `try` declare scalar, string, list, map and interface
locals `volatile`, because C does not guarantee the value of a local modified
between `setjmp` and `longjmp` otherwise. Class locals in such functions are
promoted to arena pointers so the pointer variable can be volatile while the
object stays ordinary memory.

## 15.19 The native path vs the VM path

| Feature | VM | AOT |
|---|---|---|
| portability | high | requires cc |
| full language | yes | subset |
| GC | yes | no |
| threads | yes | yes (pthreads subset) |
| channels | yes | yes (bounded FIFO) |
| Shared | yes | yes (mutex cell) |
| tasks | yes | yes (synchronous) |
| startup | load/verify | map/relocate |
| speed | interpreter | native |
| debugging | custom | gdb/standard |

Use the VM for the full language, tests and hardware bytecode. Use AOT for
short-lived native tools in the supported subset.

## 15.20 Future: LLVM or direct

A production native backend could:

1. emit LLVM IR and use LLVM’s optimizer/backend;
2. emit x86-64/ARM assembly with a register allocator;
3. use a library such as Cranelift or QBE.

The C99 backend is a deliberate bootstrap: it proves the front end and the
semantics before investing in a machine-code backend. The book does not claim
LLVM support today.

## 15.21 What to remember

- AOT emits C99 and uses `cc` for native code.
- It supports primitives, strings, lists, maps, classes, enums, payload enums,
  interfaces, string exceptions, function values, C FFI, atoms, threads,
  channels, `Shared` and synchronous tasks.
- `--exe` produces a binary in one command.
- Strings, lists, maps and captures allocate from a mutex-protected arena freed
  at exit; unjoined threads are joined before destruction.
- Lists are pointer handles and alias like VM lists.
- Maps support iteration, explicit `Map_*` boundary types and string/int/bool
  keys; nested maps remain unsupported.
- Closures have documented subset limits; pointers and device classes are
  VM-only.
- FFI is direct C; ABI mismatches surface through the host C compiler.
- Atoms, threads, channels, `Shared` and synchronous tasks are implemented.
  The arena is mutex-protected and unjoined threads are joined at exit.
- AOT interface values are copied unions; interface methods are primitive/string
  only.
- LLVM/direct codegen is future work.

Next: [bare metal: MCU, MMIO, interrupts](16-x-hardware.md).
