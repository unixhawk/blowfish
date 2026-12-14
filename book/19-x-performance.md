# 19. Performance: measuring, not guessing

Performance work begins with a measurement and ends with a measurement. This
chapter explains what to measure in a bytecode VM, how to read the numbers, and
which optimizations are worth doing.

## 19.1 Metrics

| Metric | Unit | What it tells you |
|---|---|---|
| instructions | VM steps | deterministic work |
| wall time | ms | real latency |
| max RSS | KiB | process memory |
| heap peak | bytes | script allocation |
| bytecode size | bytes | flash footprint |
| GC pauses | µs | latency spikes |
| frames | count | recursion depth |

`instructions` is deterministic for a single-threaded program. Wall time is
noisy. Report both, and report the machine.

## 19.2 The benchmark harness

`bench/run.sh` runs workloads, compiles `.x` to `.neb` once, discards warmup
runs, and prints CSV:

```
name,instructions,wall_ms,max_rss_kb,status
```

Workloads include control loops, map build, string build, GC churn, enum
dispatch. Numbers must be generated on the test host and recorded with the
commit and compiler flags. Do not commit invented numbers.

## 19.3 What the VM spends time on

- dispatch (switch or computed goto);
- stack push/pop;
- tag checks;
- call/frame setup;
- allocation and GC;
- hash lookups for maps/methods;
- FFI boundaries.

A profile tells you which one dominates. Without a profile, optimization is
folklore.

## 19.4 Dispatch

A `switch` is portable; computed goto is faster on GCC/Clang. A superinstruction
(`LOAD_ADD`) reduces dispatches. Direct threading stores handler addresses in
bytecode, which is less portable and harder to serialize.

X keeps `switch` for clarity. The AOT path removes dispatch entirely for its
subset.

## 19.5 Allocation

Allocation is often the real cost:

- every string concatenation allocates;
- every list growth may reallocate;
- every class instance is a map;
- every enum payload allocates an `EnumVal`.

Techniques:

- reserve capacity;
- reuse buffers;
- avoid temporary strings;
- use the no-GC profile for bounded workloads;
- pool small objects.

## 19.6 GC

Mark-and-sweep cost is proportional to live objects + heap size. A large heap
with few live objects still costs a full sweep. Tuning:

- raise the threshold to collect less often;
- lower it to reduce peak memory;
- avoid long-lived cycles;
- measure pause time, not just throughput.

A generational collector would help allocation-heavy programs; X does not have
one yet.

## 19.7 Maps

X maps keep insertion order. String keys use an open-addressed index; non-string
keys use the linear path. A map with many non-string keys is O(n) per lookup.

Hashing a string costs O(length). Interning repeated keys can help. The
benchmark `map_build` measures this.

## 19.8 Method dispatch

Name-based dispatch scans the method table; a perfect-hash table for builtins
and a class/method scan for user methods. Inlining small methods removes the
call for hot paths.

A native compiler would use vtables or devirtualization. The VM favors
simplicity.

## 19.9 Cache effects

A VM’s value stack is contiguous; its objects are scattered. Pointer-chasing
through lists/maps is cache-unfriendly. An arena or a copying collector improves
locality.

Measure working-set size. A benchmark that fits in L1 is not a server workload.

## 19.10 Native vs bytecode

Native code is not automatically faster for tiny programs: startup, dynamic
linking and code size matter. Bytecode has a smaller footprint and faster
startup. Choose based on the workload.

AOT removes dispatch but still pays for allocation and libc calls. A benchmark
should compare both backends on the same workload.

## 19.11 A measurement protocol

1. Fix the commit, compiler and flags.
2. Build once; run multiple times.
3. Report median and maximum, not one run.
4. Separate cold start from steady state.
5. Record the CPU, memory and cache size.
6. Keep the raw CSV.
7. Re-run after every optimization.
8. Reject a change that slows any workload by more than the noise threshold.

## 19.12 What to remember

- Measure instructions, wall time, memory and pauses.
- Do not invent benchmark numbers.
- Dispatch, allocation and GC dominate most VM workloads.
- Maps and method lookup have different complexities for different keys.
- Cache locality is a first-class performance property.
- AOT and VM are different trade-offs; compare them fairly.

Next: [FFI, linking and the C ABI](20-x-ffi.md).
