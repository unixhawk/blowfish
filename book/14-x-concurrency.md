# 14. Concurrency in X

X has two concurrency models because it has two different problems:

- **cooperative tasks** for cheap, deterministic interleaving inside one VM;
- **OS threads** for parallel work and blocking operations.

They share values through explicit mechanisms: channels, `Shared`, and atomics.
Nothing is shared by accident.

## 14.1 Tasks

`spawn` creates a task. A task has its own:

- stack and stack pointer;
- frame stack;
- handler stack;
- instruction pointer;
- step budget.

The task starts suspended. `await` starts it and runs it until it completes or
yields. `yield()` gives up the remaining timeslice.

```x
val t = spawn work(1)
print(t.await())
```

Tasks share the VM’s globals and heap. That makes them cheap but requires care:
a task can see another task’s global writes.

### Scheduling

The scheduler is FIFO round-robin. Preemption happens after an instruction
quantum (`BLOW_QUANTUM`, default 1000). A lock callback is a non-preemptible
critical section: switching tasks inside it could deadlock on the same mutex.

`task_step` saves and restores the VM context. Suspended stacks/frames are GC
roots; forgetting that is a classic use-after-free.

### Await

`await`:

- returns the cached result if the task is done;
- runs the task until done otherwise;
- rejects awaiting itself;
- rejects awaiting while holding a lock.

A failed task reports an error; it does not silently return `nil`.

## 14.2 Threads

`thread f(args)` starts a POSIX thread with its own:

- VM;
- Gills heap;
- globals;
- GC.

Thread arguments may be primitives, strings, channels, `Shared`, atom or
references to those. Strings are copied into parent-owned memory and then into
the child heap. Results may be primitives or strings; strings are copied back.

`join()`:

- waits for the thread;
- reports a failed thread as a runtime error;
- is idempotent;
- copies a string result into the joining VM.

Thread globals are isolated. A thread does not see the parent’s script globals.

### Memory budget

Threads share one atomic group budget. `BLOW_MAX_BYTES` applies to the sum of all
live heaps, not to each thread separately. The budget is charged on allocation
and released when a VM frees its blocks.

## 14.3 Channels

`channel(cap)` creates a bounded FIFO. Capacity must be at least 1 and at most
1,048,576.

```x
val ch = channel(4)
ch.send(1)
print(ch.recv())
ch.close()
```

- `send` blocks when full; `recv` blocks when empty.
- Strings are copied into channel-owned memory, then into the receiver’s heap.
- `close` wakes waiters, rejects further sends, and lets receivers drain.
- After draining, `recv` returns `nil`.
- Channels are owned by the creating VM and freed after threads join.

### Select

`select(cases, [timeout_ms])` waits on multiple cases:

- receive: a channel or `{ch: c}`;
- send: `{ch: c, send: v}`;
- default: `{default: true}`;
- timeout in milliseconds.

It returns:

- `[index, value]` for receive;
- `[index, nil]` for send/default;
- `nil` on timeout or when all receive cases are closed.

It scans from a rotating offset and yields between passes, so it works with
tasks and threads. A send on a closed channel is an error.

## 14.4 Shared

`Shared(value)` is a mutex-protected cell.

```x
val counter = Shared(0)
counter.add(1)
print(counter.get())
```

It deep-copies primitives, strings, lists, maps and classes into host memory, so
threads never share VM heap pointers.

Methods:

- `get()` — returns a copy in the caller’s heap;
- `set(v)` — replaces the stored value;
- `add(n)` — primitive addition;
- `lock(f)` — holds the mutex while `f(current)` runs, stores a primitive result
  of the same kind, returns the new value.

`lock` is a critical section: `yield`/`await` inside are rejected, and task
preemption is suspended.

### Zero-copy views

A pointer or slice stored in `Shared` becomes a `SharedBuffer`:

- data, length, element metadata;
- atomic reference count;
- mutex.

Every `get()` in every VM attaches a reference and creates a grant over the same
bytes. Writes through one view are visible through another, serialized by the
buffer lock. The buffer survives until the last VM releases it.

A string slice cannot be shared.

## 14.5 Atoms

`atom(value)` provides `load`/`store` with explicit ordering:

```x
val a = atom(0)
a.store(1, seq_cst)
print(a.load(acquire))
```

Supported orderings: `relaxed`, `acquire`, `release`, `seq_cst`. `acqrel` is
reserved for future read-modify-write operations and is rejected today.

Atoms exist for simple flags and counters, not for replacing locks on complex
data.

## 14.6 Memory model for concurrency

- Tasks share one VM and one heap. Synchronization is cooperative; a task switch
  is a safe point.
- Threads have separate heaps. No pointer crosses without a copy or a Shared
  buffer.
- Channels copy values; they do not transfer heap ownership.
- `Shared` copies values and owns its buffer.
- Atomics provide ordering only for the atomic cell, not for arbitrary memory.

The model is intentionally conservative. If two threads need to share mutable
data, they use `Shared`; if they need to communicate, they use a channel.

## 14.7 Deadlocks and failures

A thread can deadlock on a lock or a full channel. X detects some cases:

- `yield`/`await` while holding a lock is rejected;
- awaiting a task from itself is rejected;
- a failed thread reports an error at join;
- a closed channel rejects sends;
- `select` has a timeout.

X does not have a full deadlock detector. A program that blocks forever blocks
forever; the host limit/deadline is the safety net.

## 14.8 What to remember

- Tasks are cooperative and share one VM.
- Threads are isolated VMs with copied boundaries.
- Channels copy values and block on capacity.
- `select` supports receive, send, default and timeout.
- `Shared` deep-copies values; views are zero-copy with a lock.
- Atomics support explicit orderings.
- Memory budgets are aggregate across threads.
- Concurrency bugs are design bugs first, runtime bugs second.

Next: [native code and AOT](15-x-native.md).
