#!/bin/sh
# Blowfish benchmark runner. No results are committed; run it on the test host.
# Usage: [BIN=path] [REPS=5] [WARMUP=1] sh run.sh [workload ...]

set -u

here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
BIN=${BIN:-"$here/../blow"}
REPS=${REPS:-5}
WARMUP=${WARMUP:-1}

case $REPS in
    ''|*[!0-9]*) echo "bench: REPS must be a non-negative integer" >&2; exit 2 ;;
esac
case $WARMUP in
    ''|*[!0-9]*) echo "bench: WARMUP must be a non-negative integer" >&2; exit 2 ;;
esac
case $BIN in
    */*) [ -x "$BIN" ] ||
         { echo "bench: not executable: $BIN" >&2; exit 2; } ;;
    *) command -v "$BIN" >/dev/null 2>&1 ||
       { echo "bench: not found: $BIN" >&2; exit 2; } ;;
esac

TIME_BIN=
if [ -x /usr/bin/time ]; then
    TIME_BIN=/usr/bin/time
fi

# Milliseconds from the monotonic-ish wall clock. Falls back to whole seconds
# when the host date does not support %N (GNU coreutils does).
now_ms() {
    ns=$(date +%s%N 2>/dev/null) || ns=
    case $ns in
        ''|*[!0-9]*) echo $(( $(date +%s) * 1000 )) ;;
        *) echo $(( ns / 1000000 )) ;;
    esac
}

workloads=$*
if [ -z "$workloads" ]; then
    workloads="control_loop map_build string_build gc_churn enum_dispatch"
fi

tmp=${TMPDIR:-/tmp}/blow-bench.$$
trap 'rm -f "$tmp.time" "$tmp.err" "$tmp.neb"' 0 1 2 3 15

echo "name,instructions,wall_ms,max_rss_kb,status"

for name in $workloads; do
    src=$here/$name.x
    if [ ! -f "$src" ]; then
        echo "$name,0,0,0,2"
        continue
    fi

    # Compile once so timed runs measure the VM, not the front end.
    rm -f "$tmp.neb"
    target=$src
    if "$BIN" build "$src" "$tmp.neb" >/dev/null 2>&1; then
        [ -f "$tmp.neb" ] && target=$tmp.neb
    fi

    k=0
    while [ "$k" -lt "$WARMUP" ]; do
        "$BIN" run "$target" >/dev/null 2>&1 || :
        k=$((k + 1))
    done

    k=0
    while [ "$k" -lt "$REPS" ]; do
        rss=0
        t0=$(now_ms)
        if [ -n "$TIME_BIN" ]; then
            "$TIME_BIN" -f '%M' -o "$tmp.time" \
                "$BIN" run "$target" >/dev/null 2>"$tmp.err"
            st=$?
            rss=$(cat "$tmp.time" 2>/dev/null)
            [ -n "$rss" ] || rss=0
        else
            "$BIN" run "$target" >/dev/null 2>"$tmp.err"
            st=$?
        fi
        t1=$(now_ms)
        echo "$name,0,$((t1 - t0)),$rss,$st"
        k=$((k + 1))
    done
done
