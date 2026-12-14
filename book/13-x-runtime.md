# 13. The X runtime and memory model

The VM is not only an interpreter; it is a memory manager, a scheduler, an
exception unwinder and an FFI boundary. This chapter explains how X represents
and manages memory at runtime.

## 13.1 Values

A `Value` is a tagged union:

- nil, bool, int64, double;
- string (pointer + length);
- list, map, enum;
- pointer, slice;
- task, thread, channel, Shared, atom, closure.

The tag decides which operations are legal. The verifier removes many checks,
but the VM still checks dynamic values (`any`, host results, collection
elements).

## 13.2 The value stack

The VM has a growable `Value` stack. Function calls push arguments and locals;
expressions push temporaries. Frames record a base index into this stack.

The stack is a GC root. Every value reachable from it must be marked, including
values held by suspended tasks.

## 13.3 Gills

Gills is the tracked heap. Every allocation records:

- pointer;
- size;
- mark bit.

It also tracks `used`, `peak`, an optional `limit`, and a shared group budget for
threads. `BLOW_MEM_TRACE=1` prints stats; `BLOW_MAX_BYTES` sets a limit.

Gills does not know about object types. The GC walks typed roots and marks
blocks by pointer. A block that is not marked is freed at sweep time.

## 13.4 Mark-and-sweep

The collector:

1. clears all marks;
2. marks globals, stack, frames, task contexts, lock arguments, shared buffers;
3. recursively marks list items, map keys/values, enum payloads, class fields;
4. frees unmarked blocks;
5. updates the threshold.

It runs at a safe point between instructions. Running GC inside an allocation
that is halfway through constructing an object would expose uninitialized
fields to the marker.

### Roots are the fragile part

Missing a root causes a live object to be freed. Extra roots cause leaks. X’s
roots include:

- VM globals;
- the value stack;
- frames;
- suspended task stacks/frames/handlers;
- task arguments and results;
- lock arguments;
- shared buffer references;
- native result grants;
- string-slice pointer arrays.

The book calls this out because it is the most common source of “impossible”
VM bugs.

## 13.5 No-GC profile

`BLOW_NO_GC=1` disables collection on the host. On MCU it is always disabled.
Memory grows until the limit and then stops deterministically. This is useful
for:

- latency-sensitive code;
- firmware;
- tests that need predictable memory;
- debugging leaks.

It is not useful for long-running programs that allocate continuously.

## 13.6 Grants

A grant is external memory registered with the VM:

```c
BlowfishGrant g = { "uart0", buffer, size, READ | WRITE };
blow_grant(vm, &g);
```

The VM stores name, base, length, permissions and a generation. `grant("name")`
returns a pointer at offset zero. Grants are not GC-managed: the host owns the
memory.

Revoking a grant increments the generation. Old pointers fail the generation
check, which prevents use-after-revoke.

## 13.7 Pointers

A pointer is `(grant, offset, generation, element kind)`.

- `read`/`write` operate on one element;
- `p + n` advances `n` elements;
- `offset(n)` is the same for non-negative n;
- `as_slice(n)` creates a slice of `n` elements;
- bounds and generation checks run on every access;
- `raw` is required at compile time.

A pointer does not own memory. It is a checked view.

## 13.8 Slices

A slice is `(grant, offset, length, generation, element kind)`.

- `len()` returns elements, not bytes;
- `read(i)`/`write(i)` use element width;
- `ptr()` returns a pointer to the first element;
- aggregate slices expose `read(i)` as a class instance and `write(i, obj)` as
  field serialization;
- string slices expose `read(i)` as a string;
- `Shared` slices use a zero-copy buffer with a lock.

On the C side, `BlowSlice.len` is bytes; on the X side it is elements. The
boundary converts.

## 13.9 Device views

A `@device` class is a map with hidden metadata:

```
__class, __grant, __offset, __gen
```

Field access reads/writes the grant at `offset + field.offset`. Nested device
fields become sub-views. This is how X touches MMIO without a native C shim.

Construction from an integer address creates a reserved grant over that
address. This is powerful and dangerous; `raw` is mandatory.

## 13.10 Shared buffers

`Shared` stores values in host memory. Primitives are copied; lists/maps/classes
are deep-copied; pointer/slice views become reference-counted `SharedBuffer`
objects with:

- data, length, element metadata;
- an atomic reference count;
- a mutex.

Each VM that materializes a slice attaches a reference; the VM releases it at
shutdown. The slice grant points directly at the shared buffer, so writes are
visible across threads and are serialized by the buffer lock. Native calls lock
the views they receive for the duration of the call.

A string slice cannot be shared, because the strings would need per-element
ownership across heaps.

## 13.11 Exceptions and cleanup

`OP_TRY` pushes a handler; `OP_THROW` pops frames until a handler matches. During
unwinding, locks held by abandoned frames are released. A `catch` binds the
thrown value.

VM faults (bad opcode, invalid stack) are not catchable. They terminate the run
with a diagnostic.

## 13.12 Host functions

A host function receives `BlowfishValue` arguments and returns a
`BlowfishValue`. The VM:

1. converts X values to `BlowfishValue`;
2. copies strings into temporary NUL-terminated buffers;
3. passes slices as borrowed views;
4. locks shared views;
5. calls the function;
6. validates and copies the result.

A host result slice may be numeric, a fixed-layout class, or an array of C
strings. Null pointers, oversized lengths, non-readable permissions and partial
elements are rejected.

## 13.13 Memory limits

Limits are enforced by Gills. Threads share one atomic group budget, so N
threads cannot each consume the full limit. On limit exhaustion, the VM aborts
with a diagnostic because there is no recovery path yet. A future version could
throw a catchable limit error.

## 13.14 What to remember

- Values are tagged; the VM checks dynamic cases.
- The stack and frames are GC roots.
- Gills tracks every heap block and its size.
- Mark-and-sweep needs complete roots; missing roots corrupt the heap.
- No-GC trades convenience for determinism.
- Grants own external memory; pointers and slices are checked views.
- Device classes map fields onto memory.
- Shared buffers are reference-counted, locked and zero-copy.
- Host results must be validated, not trusted.

Next: [concurrency in X](14-x-concurrency.md).
