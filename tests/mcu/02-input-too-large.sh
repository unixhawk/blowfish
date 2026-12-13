#!/bin/sh
# The MCU image has a fixed 1 MiB input buffer; a larger file must be reported
# as too large instead of being silently truncated and failing to parse.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
MCU=${MCU:-$ROOT/blow-mcu-test}
if [ ! -x "$MCU" ]; then
    echo "MISSING $MCU"
    exit 1
fi

d=$(mktemp -d)
cleanup() {
    rm -f "$d/big.neb"
    rmdir "$d" 2>/dev/null || :
}
trap cleanup EXIT

head -c 1048577 /dev/zero >"$d/big.neb"
err=$("$MCU" "$d/big.neb" 2>&1 >/dev/null || true)
case "$err" in
*"input too large"*) echo "ok      mcu input too large" ;;
*)
    echo "FAIL    mcu input too large"
    printf '%s\n' "$err"
    exit 1
    ;;
esac
