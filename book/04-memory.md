# 4. Memory: stack, heap, alignment, caches

Programs are not only instructions. They are instructions operating on data, and
data lives somewhere. This chapter explains the memory hierarchy, how objects
are laid out, why padding exists, and why two programs with the same algorithm
can differ by an order of magnitude.

## 4.1 The address space

A process sees a virtual address space. The kernel and the MMU map pages of
virtual memory to physical memory or to files. A pointer is a virtual address.

Typical x86-64 Linux layout:

```
high addresses
    stack        grows down
    ...
    shared libraries
    ...
    heap         grows up
    ...
    BSS          zero-initialized globals
    data         initialized globals
    text         code (read + execute)
low addresses
```

The exact layout is not part of the language, but it explains:

- why a stack overflow is a segmentation fault;
- why a heap address and a stack address are far apart;
- why writing past an array may corrupt unrelated data.

## 4.2 Stack allocation

The stack is a LIFO region. A function call reserves a frame; returning releases
it. Stack allocation is just moving the stack pointer.

Advantages:

- extremely fast;
- automatically freed;
- cache-friendly for locals.

Limits:

- lifetime tied to the frame;
- size limited (often 8 MiB per thread on Linux);
- not suitable for objects that outlive the call;
- recursion can exhaust it.

X’s VM does not use the C stack for script locals; it uses a value stack in the
VM. The MCU profile uses a separate static heap. The AOT backend uses C locals,
which live on the C stack.

## 4.3 Heap allocation

The heap is a region from which an allocator hands out blocks. `malloc` and
`free` are the C interface; a language runtime may use a different allocator.

An allocator must track:

- which blocks are free;
- their sizes;
- alignment;
- fragmentation;
- thread safety.

Common strategies:

- **bump allocator** — allocate by increasing a pointer; free everything at
  once. Fast, used in arenas and compilers.
- **free-list** — keep a list of free blocks; first-fit, best-fit, segregated.
- **buddy allocator** — split power-of-two blocks; predictable, some internal
  fragmentation.
- **slab allocator** — fixed-size objects; used by kernels and runtimes.

X’s freestanding MCU profile uses a first-fit free-list with block splitting
and coalescing. Gills records every allocation’s size so the VM can report and
limit usage.

### Fragmentation

External fragmentation means free memory exists but not in contiguous chunks.
Internal fragmentation means a block is larger than requested. A long-running
service with mixed allocation sizes can fragment even with plenty of free
memory. This is why arenas and size classes exist.

## 4.4 Alignment and padding

A type has an alignment requirement: the address must be a multiple of it.
`i64` is usually 8-byte aligned; `f64` too; `u8` is 1.

A struct places fields at aligned offsets. Padding fills the gaps:

```c
struct S {
    char a;    // offset 0
    // 3 bytes padding
    int  b;    // offset 4
    char c;    // offset 8
    // 7 bytes padding to make sizeof(S) a multiple of 8
};
```

On x86-64, `sizeof(S)` is 16, not 9. Field order matters: putting larger fields
first often reduces padding.

### Why alignment exists

- hardware may require aligned accesses;
- cache lines and memory buses prefer aligned data;
- atomic operations may require alignment;
- vector instructions often require 16/32-byte alignment.

Misaligned access is slow on x86 and a fault on some architectures.

X exposes layout intrinsics:

```
size_of(T)
align_of(T)
offset_of(T, field)
```

The AOT backend and the VM use the same field table, so a native slice and a
script field access agree on offsets.

## 4.5 Endianness

Endianness is the order of bytes in a multi-byte value.

- little-endian: least significant byte first (`x86`, most ARM configurations);
- big-endian: most significant byte first (some network and embedded formats).

When you write a 32-bit register to memory or serialize an integer to a file,
endianness decides the bytes. X’s `.neb` is little-endian; network protocols are
big-endian; a device may be either. The `@endian` annotation exists in the
language design for this reason.

## 4.6 Caches

The CPU does not read memory one byte at a time. It reads cache lines, typically
64 bytes. Caches are hierarchical:

```
registers -> L1 -> L2 -> L3 -> RAM
```

Access patterns matter:

- sequential access is fast (prefetching, full cache lines);
- random access is slower;
- false sharing: two threads writing different variables in the same cache line
  cause cache-coherence traffic.

A linked list traversal is cache-unfriendly; a contiguous array is friendly.
This is why “the same algorithm” in two data layouts performs differently.

> **Gotcha**
> A benchmark that fits in L1 measures the CPU, not the program. Always report
> the working set size and the cache hierarchy.

## 4.7 Virtual memory and pages

The MMU maps virtual pages (usually 4 KiB, sometimes 2 MiB/1 GiB huge pages) to
physical frames. A page fault occurs when a mapping is missing or the access is
not allowed.

Consequences:

- allocating memory may only reserve virtual address space until first touch;
- `mmap` can map files directly;
- guard pages catch stack overflow;
- `mprotect` can make memory read-only or non-executable.

W^X means a page is writable or executable, not both. X’s bytecode is immutable
at runtime; a native JIT would need to handle W^X.

## 4.8 Memory safety

Classes of memory bugs:

| Bug | What happens |
|---|---|
| use-after-free | access memory already returned to the allocator |
| double free | free the same block twice |
| buffer overflow | write past the end of an allocation |
| uninitialized read | read bytes never written |
| null dereference | access address zero |
| dangling pointer | pointer outlives the object |
| data race | concurrent unsynchronized access |

Languages prevent some statically, some at runtime, some not at all. X uses:

- range checks on fixed-width integers;
- bounds checks on slices and lists;
- grants with permissions and generations;
- a `raw` gate for pointer access;
- GC for script heap objects;
- generation checks on pointers;
- checked arithmetic in the VM.

It is not a formally verified language, and the book does not pretend it is.

## 4.9 Garbage collection

A collector reclaims unreachable heap objects. The classic algorithms:

- **mark-and-sweep** — mark reachable objects, free unmarked ones. Simple,
  stop-the-world, fragmentation possible.
- **copying** — copy live objects to another semispace. Fast allocation, moving,
  half the memory.
- **reference counting** — free when count reaches zero. Immediate, but cycles
  leak without a cycle collector.
- **generational** — most objects die young; collect young generations often.

X uses mark-and-sweep on the host. Roots are globals, the value stack, frames,
suspended task contexts, lock arguments and shared buffers. The collector runs
at safe points between instructions, never inside an allocation.

The no-GC profile disables collection: memory grows to the limit and then stops
deterministically. That is useful on MCU and for latency-sensitive code.

## 4.10 Arenas and lifetimes

An arena allocates from a large block and frees everything at once. Compilers
use arenas for AST nodes; a request handler may use one per request.

Advantages:

- no per-object free;
- excellent locality;
- predictable lifetime.

Limits:

- cannot free individual objects;
- must not outlive the arena.

X’s AST uses an arena; the VM’s Gills heap is a tracked allocator, not an arena.

## 4.11 What to remember

- Virtual memory is pages; the stack and heap are regions in it.
- Stack allocation is fast and frame-scoped; heap allocation is flexible.
- Alignment and padding change struct size and field offsets.
- Endianness decides byte order.
- Caches reward locality and punish random access.
- Memory safety is a spectrum; know which checks your language performs.
- GC trades determinism for convenience; no-GC trades convenience for
  predictability.
- Arenas are a lifetime strategy, not just an allocator.

Next: [types, values and semantics](05-types.md).
