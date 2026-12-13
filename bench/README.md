# Blowfish benchmark harness

Small, self-contained workloads for the `.x` language and the VM. There are no
committed measurements: numbers must be generated on the test host, with the
commit and compiler flags recorded next to the results.

This directory is not wired into the `Makefile` yet.

## Usage

From the repository root:

```sh
sh bench/run.sh                     # all workloads, 5 timed runs each
REPS=3 sh bench/run.sh              # fewer runs
sh bench/run.sh control_loop        # one workload
BIN=./blow REPS=7 sh bench/run.sh   # explicit binary
```

`run.sh` runs each program `REPS` times (default 5) after `WARMUP` untimed runs
(default 1). It prints one CSV row per timed run:

```
name,instructions,wall_ms,max_rss_kb,status
```

- `instructions` is `0` for now. The VM keeps a step counter, but the CLI does
  not expose it; adding an output flag or API is VM support work, not a harness
  change.
- `wall_ms` is measured around the whole process: VM start, `.neb` load,
  execution and the print sink. Compilation is excluded by building the `.neb`
  once per workload before the warmup.
- `max_rss_kb` comes from `/usr/bin/time -f '%M'` when that binary exists and
  is `0` otherwise. It is the process peak, not only the Gills heap.
- `status` is the exit status of that run; `2` means the workload file was
  missing. Build failures fall back to running the `.x` source, and the run
  status then shows the error.

`BIN` must be the `blow` CLI (it needs both `build` and `run`); `blow-runner`
cannot compile `.x`. `BIN` defaults to `../blow` relative to this directory.

The script only prints raw runs. Compute medians and maxima outside it so the
distribution stays visible; the methodology in `BENCHMARKS.md` asks for the
median and the maximum, not a single average.

## Workloads

| Program | What it exercises |
|---|---|
| `control_loop.x` | integer arithmetic, branches, function calls, `while` |
| `map_build.x` | map insertion, integer keys, repeated lookups, `len` |
| `string_build.x` | string concatenation, allocation and copying |
| `gc_churn.x` | short-lived lists, dropped references, GC pressure |
| `enum_dispatch.x` | payload enums, `match`, method/function dispatch |

Each program is self-contained and prints one line, but the runner discards
stdout. The iteration counts are intentionally modest so a full default run is
short; change them in the `.x` files when a longer measurement is wanted, and
record the change with the results.

## Caveats

- Run on the test host, on an otherwise idle machine. Do not compare numbers
  from different hosts, CPUs or load conditions.
- Use the same `blow` build, flags and `.neb` version across compared runs.
- `wall_ms` resolution is 1 ms when GNU `date` supports `%N`; on hosts without
  `%N` the fallback is whole seconds and is only useful for coarse checks.
- ASan/UBSan builds change timing and memory; keep them in a separate series.
- The harness does not claim any result. A measurement is valid only when the
  command, host, commit and revision of the workloads are recorded.
