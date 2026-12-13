#!/bin/sh
# Builds a native sidecar in a temporary cwd with a bare output filename, then
# runs it from another cwd. This exercises the "./name.native.so" dlopen path.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
BIN=${BIN:-$ROOT/blow}
RUNNER=${RUNNER:-$ROOT/blow-runner}
case $BIN in
/*) ;;
*) BIN=$(CDPATH= cd -- "$(dirname -- "$BIN")" && pwd)/$(basename -- "$BIN") ;;
esac
case $RUNNER in
/*) ;;
*) RUNNER=$(CDPATH= cd -- "$(dirname -- "$RUNNER")" && pwd)/$(basename -- "$RUNNER") ;;
esac
src=$ROOT/tests/native/01-extract.x
exp=$ROOT/tests/native/01-extract.expected

d=$(mktemp -d)
cleanup() {
    rm -f "$d"/a.x "$d"/out.neb "$d"/out.native.c \
          "$d"/out.native.bridge.c "$d"/out.native.so
    rmdir "$d" 2>/dev/null || :
}
trap cleanup EXIT

cp "$src" "$d/a.x"
( cd "$d" && "$BIN" build --link a.x out.neb ) >/dev/null
[ -f "$d/out.native.so" ]

got=$( cd "$d" && "$BIN" run out.neb )
want=$(cat "$exp")
if [ "$got" != "$want" ]; then
    echo "FAIL    cwd-relative --link"
    printf 'want: %s\ngot:  %s\n' "$want" "$got"
    exit 1
fi
echo "ok      cwd-relative --link"

if [ -x "$RUNNER" ]; then
    got=$( cd "$d" && "$RUNNER" run out.neb )
    if [ "$got" != "$want" ]; then
        echo "FAIL    cwd-relative --link (runner)"
        exit 1
    fi
    echo "ok      cwd-relative --link (runner)"
fi
