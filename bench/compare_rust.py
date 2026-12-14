#!/usr/bin/env python3
"""Compare X VM, X AOT and Rust on small equivalent workloads."""

import argparse
import os
import platform
import shutil
import statistics
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BENCH = ROOT / "bench"

WORKLOADS = {
    "base": [
        ("control_loop", BENCH / "control_loop.x", BENCH / "rust" / "control_loop.rs"),
        ("map_build", BENCH / "map_int_build.x", BENCH / "rust" / "map_int_build.rs"),
        ("string_build", BENCH / "string_build.x", BENCH / "rust" / "string_build.rs"),
        ("enum_dispatch", BENCH / "enum_dispatch.x", BENCH / "rust" / "enum_dispatch.rs"),
    ],
    "long": [
        ("control_loop", BENCH / "compare" / "control_loop.x",
         BENCH / "compare" / "control_loop.rs"),
        ("map_build", BENCH / "compare" / "map_int_build.x",
         BENCH / "compare" / "map_int_build.rs"),
        ("string_build", BENCH / "compare" / "string_build.x",
         BENCH / "compare" / "string_build.rs"),
        ("enum_dispatch", BENCH / "compare" / "enum_dispatch.x",
         BENCH / "compare" / "enum_dispatch.rs"),
    ],
}


def run(cmd, cwd=None, timeout=120):
    return subprocess.run(
        cmd, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        text=True, timeout=timeout,
    )


def prefix_with_taskset(cmd, cpu):
    if cpu is None:
        return cmd
    taskset = shutil.which("taskset")
    return [taskset, "-c", str(cpu)] + cmd if taskset else cmd


def measure(cmd, runs, warmup, pin, timeout=120):
    actual = prefix_with_taskset(cmd, pin)
    for _ in range(warmup):
        r = run(actual, cwd=ROOT, timeout=timeout)
        if r.returncode != 0:
            raise RuntimeError("warmup failed: %s\n%s" % (" ".join(actual), r.stderr))
    times = []
    output = None
    for _ in range(runs):
        t0 = time.perf_counter_ns()
        r = run(actual, cwd=ROOT, timeout=timeout)
        t1 = time.perf_counter_ns()
        if r.returncode != 0:
            raise RuntimeError("run failed: %s\n%s" % (" ".join(actual), r.stderr))
        if output is None:
            output = r.stdout
        elif r.stdout != output:
            raise RuntimeError("nondeterministic output for %s" % " ".join(actual))
        times.append((t1 - t0) / 1e6)
    return times, output


def find_rustc(explicit):
    if explicit:
        return explicit
    env = os.environ.get("RUSTC")
    if env:
        return env
    found = shutil.which("rustc")
    if found:
        return found
    for p in ("/root/.cargo/bin/rustc", "/usr/local/cargo/bin/rustc"):
        if Path(p).exists():
            return p
    raise SystemExit("rustc not found; pass --rustc PATH")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--blow", default="./blow")
    ap.add_argument("--runner", default="./blow-runner")
    ap.add_argument("--rustc", default=None)
    ap.add_argument("--runs", type=int, default=7)
    ap.add_argument("--warmup", type=int, default=1)
    ap.add_argument("--pin", type=int, default=0,
                    help="CPU core for taskset, or -1 to disable pinning")
    ap.add_argument("--no-aot", action="store_true")
    ap.add_argument("--suite", choices=sorted(WORKLOADS), default="long")
    ap.add_argument("--csv", default=None)
    args = ap.parse_args()
    if args.runs < 1:
        raise SystemExit("--runs must be >= 1")
    pin = None if args.pin < 0 else args.pin
    rustc = find_rustc(args.rustc)
    blow = str((ROOT / args.blow).resolve()) if "/" in args.blow else args.blow
    runner = str((ROOT / args.runner).resolve()) if "/" in args.runner else args.runner

    print("host:", platform.platform(), "cpu:", platform.processor() or "?")
    print("rustc:", run([rustc, "--version"]).stdout.strip())
    try:
        rev = run(["git", "rev-parse", "--short", "HEAD"], cwd=str(ROOT)).stdout.strip()
        print("commit:", rev)
    except Exception:
        pass
    print("suite:", args.suite, "runs:", args.runs, "warmup:", args.warmup, "pin:", pin)
    print()

    results = []
    with tempfile.TemporaryDirectory(prefix="x-rust-bench-") as td:
        tmp = Path(td)
        for name, xsrc, rsrc in WORKLOADS[args.suite]:
            if not xsrc.exists() or not rsrc.exists():
                print("skip", name, "(missing source)")
                continue
            neb = tmp / (name + ".neb")
            r = run([blow, "build", str(xsrc), str(neb)], cwd=str(ROOT))
            if r.returncode != 0:
                print("skip", name, "VM build failed:", r.stderr.strip())
            else:
                try:
                    t, out = measure([runner, "run", str(neb)], args.runs,
                                     args.warmup, pin)
                    results.append((name, "x-vm", t, out))
                except Exception as e:
                    print("skip", name, "VM:", e)

            if not args.no_aot:
                aot_bin = tmp / (name + "_aot")
                r = run([blow, "aot", "--exe", str(xsrc), str(aot_bin)], cwd=str(ROOT))
                if r.returncode != 0:
                    print("skip", name, "AOT:", r.stderr.strip().splitlines()[:1])
                else:
                    try:
                        t, out = measure([str(aot_bin)], args.runs, args.warmup, pin)
                        results.append((name, "x-aot", t, out))
                    except Exception as e:
                        print("skip", name, "AOT run:", e)

            rs_bin = tmp / (name + "_rs")
            r = run([rustc, "-C", "opt-level=3", "-C", "debuginfo=0",
                     "-o", str(rs_bin), str(rsrc)], cwd=str(ROOT))
            if r.returncode != 0:
                print("skip", name, "Rust compile:", r.stderr.strip())
                continue
            try:
                t, out = measure([str(rs_bin)], args.runs, args.warmup, pin)
                results.append((name, "rust", t, out))
            except Exception as e:
                print("skip", name, "Rust run:", e)

    by_key = {(n, i): (t, o) for n, i, t, o in results}
    for name, _, _ in WORKLOADS[args.suite]:
        outs = {impl: by_key[(name, impl)][1]
                for impl in ("x-vm", "x-aot", "rust") if (name, impl) in by_key}
        if len(set(outs.values())) > 1:
            print("OUTPUT MISMATCH", name, {k: v.strip() for k, v in outs.items()})
            return 1

    rows = []
    for name, impl, times, _ in results:
        rust = by_key.get((name, "rust"))
        rel = statistics.median(times) / statistics.median(rust[0]) if rust else None
        rows.append((name, impl, statistics.median(times), min(times),
                     max(times), rel))

    print("| workload | impl | median ms | min ms | max ms | vs rust |")
    print("|---|---|---:|---:|---:|---:|")
    for name, impl, med, lo, hi, rel in rows:
        rel_s = "-" if rel is None else "%.2fx" % rel
        print("| %s | %s | %.3f | %.3f | %.3f | %s |" %
              (name, impl, med, lo, hi, rel_s))

    if args.csv:
        with open(args.csv, "w", encoding="utf-8") as f:
            f.write("workload,impl,median_ms,min_ms,max_ms,vs_rust\n")
            for name, impl, med, lo, hi, rel in rows:
                f.write("%s,%s,%.3f,%.3f,%.3f,%s\n" %
                        (name, impl, med, lo, hi,
                         "" if rel is None else "%.3f" % rel))
    return 0


if __name__ == "__main__":
    sys.exit(main())
