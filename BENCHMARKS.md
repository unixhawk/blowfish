# Blowfish — Benchmarks and measurement methodology

Status: methodology specified and a first harness exists under `bench/`
(`control_loop`, `map_build`, `string_build`, `gc_churn`, `enum_dispatch`).
No committed results exist yet and nothing here has been measured on the
target. The numbers below are targets, not measurements.

Purpose of the document: to define **what "efficient" means** for Blowfish
before we write the first optimization. Without this, any discussion about
performance is an opinion.

---

## 1. Principles

1. **Measure before you optimize.** No optimization enters the code without a
   benchmark that shows the gain and one that shows it did not break anything
   else.
2. **Count instructions, not just time.** The VM step counter is deterministic
   and reproducible on any host. Wall time is noisy.
3. **Separate per profile.** A result on desktop says nothing about a
   Cortex-M0. It is reported per target.
4. **Correctness before speed.** Every benchmark has a reference result
   produced by its C equivalent. If the output differs, the time does not
   matter.
5. **Regression = failure.** A change that slows any workload by more than 5%
   is rejected or explicitly justified.

---

## 2. Metrics

| Metric | Unit | Why it matters |
|---|---|---|
| `bytecode_bytes` | bytes | the flash occupied on the device |
| `instructions` | VM steps | the real execution cost, deterministic |
| `arena_peak` | bytes | the maximum RAM used by the script |
| `frame_peak` | bytes | the VM stack; critical on an MCU |
| `heap_peak` | bytes | the peak of the GC heap on the host |
| `gc_pause_max` | µs | the longest pause of the collector |
| `wall_time` | µs | the real latency on the target |
| `worst_case_latency` | µs | the control loop needs a maximum, not an average |
| `host_memory` | bytes | the memory of the VM itself (structures, tables) |
| `build_time` | ms | how long `cube build` takes on the host |

`instructions` must be **identical** on any host for the same input and the
same bytecode. If it is not, we have a source of nondeterminism and it is a bug.

---

## 3. Workloads

Ten planned small programs, each isolated on a single axis. Five are implemented
in `bench/` today (`control_loop`, `enum_dispatch`, `map_build`,
`string_build`, `gc_churn`); the rest are planned. Each is intended to have a
hand-written C equivalent, compiled with `-O2`, as a reference.

| # | Name | What it does | What it tests | Primary metric |
|---|---|---|---|---|
| 1 | `control_loop` | 10 000 iterations with `i32` arithmetic and branches | dispatch, loop, jumps | `instructions`, `wall_time` |
| 2 | `ring_buffer` | push/pop on a circular buffer of 256 bytes | checked indexing, access to `list` | `instructions`, `arena_peak` |
| 3 | `frame_parse` | walks a byte buffer with `ptr u8`, computes a checksum | pointers, `raw`, bounds check | `instructions`, `worst_case_latency` |
| 4 | `fir_filter` | FIR filter on a `list` of `f32` | float arithmetic, nested loops | `wall_time` (on targets with an FPU) |
| 5 | `enum_dispatch` | 100 000 `match`es on a tagged enum with 4 variants | jumps, code density | `instructions`, `bytecode_bytes` |
| 6 | `map_build` | 100 insertions + 1 000 lookups in a `map` | hash table, allocation | `instructions`, `arena_peak` |
| 7 | `string_build` | concatenation of 1 000 fragments | allocation, copying, arena pressure | `arena_peak`, `wall_time` |
| 8 | `mmio_sim` | 10 000 volatile reads/writes on a simulated register block | the cost of pointer checks, barriers | `instructions` |
| 9 | `threads_scaling` | the same computation run on 1, 2 and 4 threads | thread overhead, scaling | `wall_time`, `speedup` |
| 10 | `gc_churn` | allocates and discards 1 000 000 small objects | GC throughput, pauses | `heap_peak`, `gc_pause_max` |

Workload 8 is the most important one for the positioning of the language: if
access to hardware is slow, the whole "embedded" argument falls apart.

### 3.1 What we do **not** measure yet

- Large programs (over 2 000 lines) — no large benchmark exists yet.
- Thread scaling — `thread` exists, but there is no reproducible scaling
  harness yet; `bench/run.sh` does not measure threads.
- Module loading — cubes/modules do not exist in v0.1.

They are added as the harness grows, not before.

### 3.2 How parallelism is measured

Workloads that use `thread` are not measured through `instructions`: the
interleaving is nondeterministic, so the number of instructions no longer has a
single value.

For them we report:

- `wall_time` and `speedup` relative to the sequential variant;
- equivalence of the output with the sequential run, verified byte by byte;
- the number of threads and the topology of the machine.

There is no `--deterministic` build flag yet; a workload that uses `thread`
cannot impose a regression threshold on `instructions`.

---

## 4. Measurement targets

| Target | Why | Relevant constraints |
|---|---|---|
| Cortex-M0+ | the reference profile | no FPU, 32 KB flash, 8 KB RAM, no cache |
| Cortex-M4F | embedded with FPU | hardware FPU, 256 KB flash, 64 KB RAM |
| ARM64 Linux | embedded Linux / host | FPU, cache, OS |

On Cortex-M, cycles are measured with `DWT->CYCCNT`. On Linux, with a monotonic
`clock_gettime`. No `printf` in the measured loop.

---

## 5. Measurement protocol

1. Compile with fixed flags, recorded in the result.
2. Five runs per workload; report the **median** and the **maximum**.
3. Every run starts with the arena reset and a fresh VM.
4. Record: commit, target, flags, bytecode version.
5. Results go into `bench/results/<date>-<target>.csv` on the test host; the
   directory is gitignored and the results are not edited manually in this
   document.

CSV format:

```
workload,bytecode_bytes,instructions,arena_peak,frame_peak,wall_us,worst_us
control_loop,412,30122,0,128,91,104
```

---

## 6. Acceptance thresholds

They apply to every release, not to every commit:

| Criterion | Threshold | Reason |
|---|---|---|
| Regression per workload | ≤ 5% | measurement noise plus tolerance |
| `bytecode_bytes` aggregate | ≤ 2.0× source bytes | a language that doubles its code is not for small flash |
| `instructions` deterministic | identical on all hosts | otherwise we have a semantics bug |
| `arena_peak` | ≤ the limit configured for the MCU profile | otherwise it does not run on the target |
| `gc_pause_max` | ≤ 2 ms on host | servers cannot have long pauses |
| Correctness vs C | identical output | takes priority over any metric |

The 2.0× threshold is indicative for v0.1. It is tightened after the first real
measurements, not before.

---

## 7. The ladder of optimizations and when we enable them

Each level is enabled **only** if the benchmarks show a gain and no regression
appears.

| Level | Optimization | When | Expectation |
|---|---|---|---|
| L0 | none — correct reference | v0.1 | baseline |
| L1 | constant folding, dead code, jump threading | v0.1, at build | smaller bytecode |
| L2 | static variable slots, direct threading, superinstructions | v0.2 | 20–40% fewer dispatches |
| L3 | opcodes specialized on type from the verification facts | v0.3 | 15–40% on dynamic code |
| L4 | escape analysis → stack allocation | v0.3+ | less pressure on the arena |

The rule: **L2 does not start before L0 and L1 are green on all eight
workloads.**

---

## 8. Anti-patterns

- Optimizing dispatch before knowing the size of the bytecode.
- Measuring time on desktop and extrapolating to the MCU.
- "It looks good in a micro-benchmark" without a realistic workload.
- Introducing caches that hide the real cost on a target without a cache.
- Comparisons with Lua/Wren without the same algorithm and the same target. C
  is the reference; the rest is informative.
- Optimizations that depend on undefined behavior or on the evaluation order
  of the host's C compiler.

---

## 9. Link to the specification

- The bytecode format: `SPEC.md` §4.4.
- The pointer model and the cost of checks: `SPEC.md` §9.
- The error codes for limits: `E0401`–`E0404`, `SPEC.md` §8.2.
