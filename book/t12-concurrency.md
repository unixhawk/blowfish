# 0.13 Concurrency: tasks, threads and channels

A normal program does one thing at a time. Concurrency lets it make progress on
several things: handle a request while another is waiting, keep a UI responsive,
or use more than one CPU core. It also introduces a new class of bugs, because
the order in which things happen is no longer obvious.

X has two concurrency models:

- **tasks**: cheap cooperative units inside one VM;
- **threads**: operating-system threads, each with its own VM.

They share data only through explicit mechanisms: channels, `Shared`, and atoms.
This chapter explains each one and when to use it.

## 0.13.1 Why concurrency is hard

Imagine two functions that both do this:

```x
var total = 0

func add_one() {
    total = total + 1
}
```

If two threads run `add_one` at the same time, both may read `total`, both add
one, and both write the same result. Two increments can produce one increment.
This is a **race condition**.

Concurrency is not just “doing things at the same time”. It is designing which
operations may interleave and which must be atomic. X makes the sharing explicit
so that the answer is visible in the code.

> **In plain words.** Concurrency is like several cooks in one kitchen. They can
> work faster, but they must agree on who uses the stove, who owns which
> ingredient, and what happens when two reach for the same pan.

## 0.13.2 Tasks

`spawn` creates a task from a function call.

```x
func work(x: i64): i64 {
    return x * 2
}

val t = spawn work(5)
print(t.await())
```

Output:

```text
10
```

The task starts **suspended**. It runs when you `await` it, or when the scheduler
gets a chance after a `yield`. This makes simple task programs deterministic: a
task does not run behind your back before you ask for it.

```x
var calls = 0

func work(x: i64): i64 {
    calls = calls + 1
    return x * 2
}

val t = spawn work(5)
print("before:", calls)
print("await:", t.await())
print("after:", calls)
print("again:", t.await(), calls)
```

Output:

```text
before: 0
await: 10
after: 1
again: 10 1
```

The second `await` returns the cached result; the function does not run again.
A task is a one-shot computation, not a reusable function.

### Tasks share the VM

Tasks share the VM's globals and heap. That makes them cheap, but it also means a
task can see another task's writes. There is no automatic isolation.

```x
var log = ""

func append(s: string): i64 {
    log = log + s
    return 1
}

val a = spawn append("A")
val b = spawn append("B")

print(a.await(), b.await())
print(log)
```

Output:

```text
1 1
AB
```

The order follows the awaits. If both tasks run and yield, the order can
interleave. Do not rely on a particular interleaving unless the scheduler
guarantees it.

### `yield`

`yield()` gives up the rest of the current timeslice, allowing another task to
run.

```x
var log = ""

func worker(name: string, n: i64): i64 {
    var i = 0
    while i < n {
        log = log + name
        yield()
        i = i + 1
    }
    return i
}

val a = spawn worker("A", 3)
val b = spawn worker("B", 3)

print("start")
yield()
print("after one yield:", log)
print("results:", a.await(), b.await(), log)
```

Output:

```text
start
after one yield: A
results: 3 3 ABABAB
```

The scheduler is FIFO round-robin. After the first yield, task A has appended
`A`; later awaits let A and B alternate. The exact sequence is deterministic for
this program, but it is still a schedule, not a promise that every task runs to
completion in creation order.

### `wait until`

`wait until condition` repeatedly yields until the condition is true.

```x
var ready = false

func set_ready() {
    ready = true
}

val t = spawn set_ready()
wait until ready
print("ready")
print(t.await())
```

This is cooperative: if no other task can set `ready`, the wait loops forever.
Use it only when another task or thread can make progress.

### Task failures

If a task throws and the exception is not caught inside the task, `await` reports
the failure. A failed task does not silently return `nil`. Wrap work in
`try`/`catch` inside the task if you want to convert a failure into a value.

`await` also rejects awaiting itself and awaiting while holding a lock. Those
rules prevent a task from deadlocking on its own progress.

## 0.13.3 Threads

`thread f(args)` starts an operating-system thread.

```x
func add(a: i64, b: i64): i64 = a + b

val t = thread add(20, 22)
print("joined:", t.join())
```

Output:

```text
joined: 42
```

A thread has its own VM, its own globals and its own heap. It does not see the
parent's script globals.

```x
var shared_global = 100

func read_global(): i64 {
    return shared_global
}

val t = thread read_global()
print(t.join())
```

The thread sees its own initialisation of the global, not the parent's value.
Threads communicate through arguments, return values, channels, `Shared` and
atoms, not through accidental global sharing.

### Arguments and results

Thread arguments may be primitives, strings, channels, `Shared`, atoms, or
references to those. Strings are copied into the thread and copied back on join.
Results may be primitives or strings.

```x
func greet(name: string): string {
    return "hello, " + name
}

val t = thread greet("Ada")
print(t.join())
```

Output:

```text
hello, Ada
```

For a mutable object shared across threads, use `Shared`. Passing a plain object
reference across threads is not the intended sharing mechanism; the thread's VM
has a different heap.

### `join`

`join()` waits for the thread and returns its result.

```x
val t = thread add(1, 2)
print(t.join())
print(t.join())
```

Output:

```text
3
3
```

`join` is idempotent: the result is cached, and joining again returns the same
value. A failed thread reports a runtime error at `join`; it does not silently
return a default.

## 0.13.4 Channels

A channel is a bounded FIFO queue for passing values between tasks or threads.

```x
val ch = channel(4)

ch.send(1)
ch.send(2)

print(ch.recv())
print(ch.recv())
ch.close()
```

Output:

```text
1
2
```

`channel(cap)` creates a channel with capacity `cap`. Capacity must be at least 1
and at most 1,048,576.

- `send(v)` blocks when the channel is full.
- `recv()` blocks when the channel is empty.
- `close()` rejects further sends and lets receivers drain what is queued.
- After draining, `recv()` returns `nil`.
- Sending on a closed channel is an error.

Channels copy values. A string sent through a channel is copied; the receiver
gets its own bytes. A list or class sent through a channel should be treated as
owned by the receiver; do not keep mutating it from the sender.

### Producer and consumer

```x
func producer(ch: channel, n: i64): i64 {
    var i = 0
    while i < n {
        ch.send(i)
        i = i + 1
    }
    return n
}

val ch = channel(4)
val t = thread producer(ch, 5)

var sum = 0
var i = 0
while i < 5 {
    sum = sum + ch.recv()
    i = i + 1
}

print("sum:", sum)
print("producer:", t.join())
```

Output:

```text
sum: 10
producer: 5
```

The producer blocks when the channel is full; the consumer blocks when it is
empty. The capacity controls how far ahead the producer can run. A capacity of 1
is a tight handoff; a larger capacity is a buffer.

If the producer knows the consumer will read exactly `n` values, it does not need
to close. If the consumer reads until `nil`, the producer must close after the
last send.

```x
val ch = channel(2)
ch.send(1)
ch.send(2)
ch.close()

print(ch.recv())     // 1
print(ch.recv())     // 2
print(ch.recv())     // nil
```

### `select`

`select(cases, timeout_ms)` waits on several channel operations at once. Cases
can receive from a channel, send a value, or provide a default. It returns
`[index, value]` for a receive, `[index, nil]` for a send/default, and `nil` on
timeout.

```x
val a = channel(1)
val b = channel(1)

a.send(10)

val result = select([a, b], 100)
print(result)
```

Output (approximately):

```text
[0, 10]
```

`select` is advanced; use it when a program must wait on multiple inputs without
committing to one. For a first concurrency program, one channel and a bounded
loop are easier to reason about.

## 0.13.5 `Shared`

A `Shared` cell is a mutex-protected value. It is the safe way for threads to
share mutable data.

```x
val counter = Shared(0)

counter.add(1)
counter.add(1)
print(counter.get())
```

Output:

```text
2
```

Methods:

- `get()` returns a copy of the current value;
- `set(v)` replaces the value;
- `add(n)` adds a primitive to the stored primitive;
- `lock(f)` holds the mutex while `f(current)` runs, stores the result, and
  returns the new value.

A two-thread counter:

```x
func bump(c: Shared, n: i64): i64 {
    var i = 0
    while i < n {
        c.add(1)
        i = i + 1
    }
    return n
}

val counter = Shared(0)
val a = thread bump(counter, 50)
val b = thread bump(counter, 50)

print("joined:", a.join(), b.join())
print("total:", counter.get())
```

Output:

```text
joined: 50 50
total: 100
```

Without `Shared`, two threads incrementing a plain global would race. `Shared`
serialises access through a mutex.

`Shared` deep-copies primitives, strings, lists, maps and classes into host
memory. `get` returns a copy in the caller's heap. Mutating the returned copy does
not update the cell; call `set` or use `lock`.

```x
val cell = Shared([1, 2])
var copy = cell.get()
copy.push(3)
print("copy:", copy)
print("cell:", cell.get())
```

Output:

```text
copy: [1, 2, 3]
cell: [1, 2]
```

To update a stored list, use a lock callback:

```x
val cell = Shared([1, 2])

cell.lock(func(xs: list): list {
    xs.push(3)
    return xs
})

print(cell.get())
```

Output:

```text
[1, 2, 3]
```

`lock` is a critical section. It rejects `yield` and `await` inside the callback,
because switching tasks while holding the mutex could deadlock. Keep the callback
short and free of blocking operations.

## 0.13.6 Atoms

An atom is a single value with atomic load and store.

```x
func setter(a: atom i64, n: i64): i64 {
    a.store(n, release)
    return n
}

val flag = atom(0)
val t = thread setter(flag, 7)

print("join:", t.join())
print("value:", flag.load(acquire))
```

Output:

```text
join: 7
value: 7
```

Orderings:

| Ordering | Typical use |
|---|---|
| `relaxed` | no ordering with other memory; simple counters where only the value matters |
| `acquire` | a load that must see writes released by another thread |
| `release` | a store that publishes writes to another thread |
| `seqcst` | strongest, total order; use when unsure |

`load` typically uses `relaxed`, `acquire` or `seqcst`; `store` uses `relaxed`,
`release` or `seqcst`. `acqrel` is reserved for future read-modify-write
operations and is rejected today.

Atoms are for simple flags and counters, not for protecting a multi-field
invariant. If two values must change together, use a `Shared` lock. An atomic
counter does not make a list safe to mutate.

> **Gotcha.** An atomic store does not automatically make surrounding
> non-atomic writes visible unless the ordering says so. If you do not have a
> clear reason to choose a weaker ordering, use `seqcst`.

## 0.13.7 Choosing a mechanism

| Need | Mechanism |
|---|---|
| cheap cooperative work inside one VM | task (`spawn` / `await`) |
| CPU parallelism or blocking work | thread (`thread` / `join`) |
| pass values between tasks or threads | channel |
| share mutable data between threads | `Shared` |
| single flag or counter | atom |
| no sharing, just a result | arguments and return values |

Start with the simplest tool. A task with a return value is easier than a thread
and a channel. A channel is easier than shared memory. `Shared` is easier than
hand-rolled locks. Atoms are for the narrow case where a single value is enough.

## 0.13.8 Races, deadlocks and bounds

A **race** is two operations whose result depends on timing. The counter example
is a race if the increment is not protected.

A **deadlock** is a set of operations each waiting for another to finish. A
thread can block forever on a full channel, an empty channel, or a lock held by
another thread.

X detects some mistakes:

- `yield` or `await` while holding a lock is rejected;
- awaiting a task from itself is rejected;
- a failed thread reports an error at `join`;
- sending on a closed channel is an error;
- `select` can time out.

X does not have a full deadlock detector. A program that blocks forever blocks
forever. The host limit or an external timeout is the safety net.

Memory budgets are aggregate across threads. `BLOW_MAX_BYTES` applies to the sum
of live heaps, not to each thread separately. A program that creates many threads
with large heaps can exhaust the budget even if each thread looks small.

## 0.13.9 AOT and concurrency

The native C99 backend currently rejects tasks, threads, channels, `Shared` and
atoms. The VM path supports them. If you need the AOT subset, keep concurrency
out of that part of the program, or move it behind an interface that the AOT
build does not use.

## 0.13.10 Common errors

### Forgetting `await` or `join`

```x
val t = spawn work(5)
print("done")
```

The task may never run, and its result is unused. Await it, or deliberately
detach and document why.

### Assuming `spawn` runs immediately

The task is suspended until `await` or a scheduling point. Printing before the
first await sees the old state. That is a feature for determinism, not a bug.

### Assuming threads share globals

Threads have separate VMs. A thread does not see the parent's global writes. Pass
values explicitly or use `Shared`.

### Sharing a mutable object without `Shared`

Two threads mutating the same plain class or list is a race. Use `Shared` for
mutable shared state, or copy values and return results.

### A channel that is too small

A capacity of 1 with a producer that sends before the consumer starts can block
immediately. That may be correct, but it is a common source of “the program
hangs”. Increase the buffer or start the consumer first.

### Sending after close

```x
val ch = channel(1)
ch.close()
// ch.send(1)       // error
```

Close only after all senders are done.

### Reading `nil` after close

After a channel is drained, `recv` returns `nil`. Do not add it to a number or use
it as a string without a check.

### `Shared.get()` does not alias the cell

Mutating the returned list does not update the shared value. Use `set` or
`lock`.

### Using an atom for a compound invariant

An atom protects one value. Two atomics do not make a two-field update atomic.

### Holding a lock while waiting

`yield`, `await` and blocking operations inside `lock` are rejected or dangerous.
Keep the critical section short.

## 0.13.11 Exercises

1. Create a task that doubles a number and await it twice. Explain the cached
   result.
2. Print a global before and after the first `await` of a task. Explain why the
   first print sees zero.
3. Create two tasks that append letters to a global with `yield`. Print the log
   after one yield and after both awaits.
4. Create a thread that adds two numbers and join it twice.
5. Write a producer and consumer with a channel of capacity 2.
6. Write a `Shared` counter incremented by two threads 100 times each. Check the
   total.
7. Write an atomic flag set by a thread and loaded by the main thread.
8. Explain the difference between a task and a thread.
9. Explain why `Shared.get()` returns a copy.
10. What happens when you send on a closed channel?
11. What happens when you `recv` from a drained, closed channel?
12. Explain why holding a lock while awaiting can deadlock.

## 0.13.12 What to remember

- Tasks are cooperative, cheap, and share one VM; they start suspended and run
  on `await` or `yield`.
- Threads are OS threads with separate VMs; globals are not shared.
- `await` and `join` return cached results and report failures.
- Channels are bounded FIFOs; sends and receives block when full or empty.
- `close` rejects sends and lets receivers drain; then `recv` returns `nil`.
- `Shared` protects mutable data with a mutex and copies values across heaps.
- Atoms provide atomic load/store with explicit orderings for single values.
- Prefer arguments, return values and channels over shared memory.
- Concurrency bugs are design bugs: decide what may interleave.
- The AOT backend does not support any of these constructs yet.

Next: [a complete program](t13-complete-program.md).
