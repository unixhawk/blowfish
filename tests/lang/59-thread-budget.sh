#!/bin/sh
# The shared Gills budget must reject two threads whose combined heap exceeds
# the limit, even though each heap alone is below it.
set -eu
BIN=${BIN:-./blow}
src=tests/lang/fail/59-thread-budget.x
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT

if BLOW_MAX_BYTES=3000000 "$BIN" run "$src" >/dev/null 2>"$d/err"; then
    echo "thread budget: aggregate limit did not trigger"
    exit 1
fi
if ! grep -q "gills limit exceeded" "$d/err"; then
    echo "thread budget: wrong failure"
    cat "$d/err"
    exit 1
fi
echo "ok      thread aggregate budget"

if ! "$BIN" run "$src" >/dev/null 2>"$d/err2"; then
    echo "thread budget: unlimited run failed"
    cat "$d/err2"
    exit 1
fi
echo "ok      thread budget unlimited"
