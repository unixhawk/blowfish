# 8. Virtual machines: dispatch, GC, calls

A virtual machine is a program that executes another program’s instruction set.
This chapter explains the core loop, value representation, call frames, garbage
collection, exceptions, threads and the performance choices behind a bytecode
VM.

## 8.1 The core loop

A bytecode VM is a loop:

```
for (;;) {
    op = code[ip++];
    switch (op) {
    case OP_CONST: push(consts[read_u32()]); break;
    case OP_ADD:   b = pop(); a = pop(); push(add(a, b)); break;
    case OP_JUMP:  ip = read_u32(); break;
    case OP_RETURN: return_from_frame(); break;
    }
}
```

Everything else — frames, GC, exceptions — supports this loop.

### Dispatch strategies

- **switch dispatch:** one `switch` on the opcode; portable and simple.
- **computed goto:** a table of label addresses; faster on GCC/Clang.
- **direct threading:** each instruction contains the address of its handler.
- **JIT:** translate hot bytecode to machine code.

X uses a `switch`. It is portable, debuggable and good enough for a small VM.
The AOT path removes the loop entirely for a subset.

## 8.2 Value representation

A dynamic VM needs a uniform value type:

```c
typedef struct {
    ValueKind kind;
    union {
        bool b;
        int64_t i;
        double f;
        struct { const char *s; uint32_t len; } str;
        List *list;
        Map *map;
        EnumVal *enumv;
        struct { uint32_t grant, offset, gen; } ptr;
        Slice slice;
        Task *task;
        Thread *thread;
        Channel *channel;
        Shared *shared;
        Atom *atom;
        Closure *closure;
    } as;
} Value;
```

The tag is the type. The union is the payload. Every operation checks the tag
or trusts earlier verification.

### Tagged pointers / NaN boxing

Production VMs sometimes pack the tag into a pointer or use NaN payloads to save
space. X keeps an explicit tag for clarity and portability.

### Strings

X strings are immutable: pointer plus length. Concatenation allocates a new
string. A string may contain NUL bytes; `len` is authoritative. Host APIs that
expect NUL-terminated strings receive a copy.

## 8.3 Call frames

A frame records:

- chunk index;
- instruction pointer;
- base pointer into the value stack;
- handler stack for `try`;
- local count.

On call, the VM pushes a frame and sets the base. On return, it restores the
caller’s frame and pushes the result.

Recursion is bounded by the VM’s frame capacity. X checks limits and reports a
clean runtime error instead of corrupting the host stack.

## 8.4 The value stack

The VM stack is an array of `Value`. Push/pop are cheap; growth uses `realloc`.
The stack is also a GC root: every live value in it must be marked.

A stack overflow is a runtime error, not a host crash. A native compiler maps
the same idea to the C stack or a fixed frame.

## 8.5 Garbage collection

X uses mark-and-sweep:

1. clear marks;
2. mark roots: globals, stack, frames, suspended tasks, lock arguments, shared
   buffers;
3. sweep unmarked blocks;
4. reset threshold.

The collector runs at safe points between instructions, never inside an
allocation that may be holding a partially constructed object.

### Roots are subtle

Forgetting a root causes a use-after-free. Over-marking leaks. X had to add
roots for:

- suspended task stacks and frames;
- task arguments and handlers;
- `Shared` buffers referenced by slices;
- native result grants;
- lock callback arguments.

A GC bug often looks like random corruption under load, not a clean crash.

### No-GC mode

For deterministic core/MCU code, collection is disabled. Memory grows to a
configured limit; exhaustion is a controlled abort. This trades convenience for
predictability.

## 8.6 Exceptions

An exception system needs:

- a handler stack per task/frame;
- unwind information;
- cleanup for locks and temporaries;
- a catchable value (X uses a string or any value).

X pushes a handler with `OP_TRY`, removes it with `OP_END_TRY`, and `OP_THROW`
searches the handler stack. Unwinding releases locks held by the frames being
left.

Runtime errors (bad opcode, type mismatch, out-of-range) may terminate the VM
unless they are represented as catchable throws. The book distinguishes language
`throw` from VM faults.

## 8.7 Tasks and threads

X has two concurrency models:

- **tasks** — cooperative, same VM, explicit `spawn`/`await`/`yield`;
- **threads** — OS threads, separate VMs and heaps.

A task has its own stack, frames, handler stack and instruction pointer. The
scheduler swaps contexts. A thread has its own VM, GC and Gills heap; values
cross only through channels, `Shared` or copied thread arguments/results.

The VM must root suspended task contexts; otherwise GC frees values the task
will use when resumed.

## 8.8 Channels

A channel is a bounded ring buffer with a mutex and two condition variables:
not-empty and not-full. Strings are copied into channel-owned memory, then into
the receiver’s heap. Channels can be closed; receivers drain and then observe
`nil` or an error depending on the API.

`select` scans multiple channels, supports send/default/timeout cases, and
yields between attempts. It is one of the places where VM and OS scheduling meet.

## 8.9 FFI

A host function receives `BlowfishValue` arguments and returns a
`BlowfishValue`. Strings are copied for the call; slices are views into granted
memory; results are copied into the VM heap. A native sidecar is a shared
library with a table of functions and ABI version.

The VM must validate host results: null pointers, oversized slices, wrong kinds,
and partial elements. A host bug must not corrupt the VM.

## 8.10 Debugging a VM

Tools:

- instruction tracing (`BLOW_TRACE=1`);
- stack dumps on error;
- GC tracing;
- bytecode disassembly;
- sanitizers;
- a debugger attached to the VM.

Most VM bugs are one of:

- wrong stack effect;
- wrong instruction length;
- missing root;
- wrong frame base;
- uninitialized value;
- handler stack corruption.

A disassembler and an instruction trace turn “it crashes” into “opcode 42 popped
two values and pushed zero”.

## 8.11 Performance

The interpreter loop costs:

- dispatch (predictable but not free);
- tag checks;
- stack push/pop;
- call/frame setup;
- GC.

Optimizations:

- computed goto;
- inline caching for method names;
- superinstructions (`LOAD_ADD`);
- avoiding allocation for small values;
- generational GC;
- AOT/JIT.

X chooses clarity first and measures with the benchmark harness. The book’s
performance chapter explains how to measure without lying to yourself.

## 8.12 What to remember

- A VM is a dispatch loop over bytecode.
- Values need a tag and a payload; strings are immutable.
- Frames hold chunk, instruction pointer, base and handlers.
- GC roots are the hard part; missing roots cause corruption.
- No-GC mode trades convenience for determinism.
- Exceptions need handlers and cleanup.
- Tasks and threads have different isolation and scheduling.
- FFI boundaries must validate everything.
- Trace, disassemble and sanitize before guessing.

Next: [the X language](09-x-language.md).
