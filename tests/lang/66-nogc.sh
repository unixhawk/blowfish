#!/bin/sh
# The deterministic profile disables collection: a bounded program still runs.
set -eu
BIN=${BIN:-./blow}
out=$(mktemp)
trap 'rm -f "$out"' EXIT
if ! BLOW_NO_GC=1 BLOW_MAX_BYTES=1048576 "$BIN" run tests/lang/fail/66-nogc.x >"$out" 2>&1; then
    echo "no-gc: bounded run failed"
    cat "$out"
    exit 1
fi
if ! grep -q "nogc: 100 0 99" "$out"; then
    echo "no-gc: wrong output"
    cat "$out"
    exit 1
fi
echo "ok      no-gc bounded run"
