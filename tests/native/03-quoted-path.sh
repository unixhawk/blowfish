#!/bin/sh
# --link must not go through a shell: paths with spaces and quotes are passed
# as plain argv elements. The generated #include must also accept the name.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
BIN=${BIN:-$ROOT/blow}
case $BIN in
/*) ;;
*) BIN=$(CDPATH= cd -- "$(dirname -- "$BIN")" && pwd)/$(basename -- "$BIN") ;;
esac
src=$ROOT/tests/native/01-extract.x
exp=$ROOT/tests/native/01-extract.expected

d=$(mktemp -d)
name="weird 'quoted' name.x"
out="out 'q'.neb"
cleanup() {
    rm -f "$d/$name" "$d/$out" "$d/out 'q'.native.c" \
          "$d/out 'q'.native.bridge.c" "$d/out 'q'.native.so"
    rmdir "$d" 2>/dev/null || :
}
trap cleanup EXIT

cp "$src" "$d/$name"
( cd "$d" && "$BIN" build --link "$name" "$out" ) >/dev/null
[ -f "$d/out 'q'.native.so" ]

got=$( cd "$d" && "$BIN" run "$out" )
want=$(cat "$exp")
if [ "$got" != "$want" ]; then
    echo "FAIL    quoted/space paths in --link"
    printf 'want: %s\ngot:  %s\n' "$want" "$got"
    exit 1
fi
echo "ok      quoted/space paths in --link"
