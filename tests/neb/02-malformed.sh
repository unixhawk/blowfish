#!/bin/sh
# Negative .neb loader tests. Not run by tests/run.sh (that harness only
# globs *.x sources); run directly with: sh tests/neb/02-malformed.sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
BIN=${BIN:-$ROOT/blow}
RUNNER=${RUNNER:-$ROOT/blow-runner}

if [ ! -x "$BIN" ]; then
    echo "MISSING $BIN"
    exit 1
fi

d=$(mktemp -d)
cleanup() {
    rm -f "$d"/*.neb "$d/badgen" "$d/err"
    rmdir "$d" 2>/dev/null || :
}
trap cleanup EXIT

${CC:-cc} -I"$ROOT/src/bytecode" -I"$ROOT/src/value" \
    -o "$d/badgen" "$ROOT/tests/neb/badgen.c"
"$d/badgen" "$d"

fail=0
for f in "$d"/*.neb; do
    name=$(basename "$f")
    if "$BIN" run "$f" >/dev/null 2>"$d/err"; then
        echo "FAIL    $name (accepted)"
        fail=1
    else
        if ! grep -q "blow:" "$d/err"; then
            echo "FAIL    $name (no loader diagnostic)"
            fail=1
        else
            echo "ok      $name ($(cat "$d/err"))"
        fi
    fi
    if [ -x "$RUNNER" ]; then
        if "$RUNNER" run "$f" >/dev/null 2>/dev/null; then
            echo "FAIL    $name (runner accepted)"
            fail=1
        else
            echo "ok      $name (runner rejected)"
        fi
    fi
done
exit $fail
