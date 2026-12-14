#!/bin/sh
# AOT core: compile the generated C with the host compiler and compare output.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
BIN=${BIN:-$ROOT/blow}
CC=${CC:-cc}
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
for src in "$ROOT"/tests/aot/*.x; do
    name=$(basename "$src" .x)
    "$BIN" aot "$src" "$d/$name.c" >/dev/null
    "$CC" -std=c11 -O2 -pthread -o "$d/$name" "$d/$name.c"
    "$d/$name" >"$d/$name.out"
    if ! diff -u "$ROOT/tests/aot/$name.expected" "$d/$name.out"; then
        echo "FAIL    aot $name"
        exit 1
    fi
    echo "ok      aot $name"
done
