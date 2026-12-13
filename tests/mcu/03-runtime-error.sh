#!/bin/sh
# A VM runtime failure must produce a defined diagnostic in the MCU image.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
BIN=${BIN:-$ROOT/blow}
MCU=${MCU:-$ROOT/blow-mcu-test}
if [ ! -x "$MCU" ]; then
    echo "MISSING $MCU"
    exit 1
fi

d=$(mktemp -d)
cleanup() {
    rm -f "$d/a.neb"
    rmdir "$d" 2>/dev/null || :
}
trap cleanup EXIT

"$BIN" build "$ROOT/tests/mcu/fail/02-runtime.x" "$d/a.neb" >/dev/null
err=$("$MCU" "$d/a.neb" 2>&1 >/dev/null || true)
case "$err" in
*"runtime error"*) echo "ok      mcu runtime error" ;;
*)
    echo "FAIL    mcu runtime error"
    printf '%s\n' "$err"
    exit 1
    ;;
esac
