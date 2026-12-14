#!/bin/sh
# A native slice element class must have a fixed numeric layout. A class with
# a string field has no fixed byte layout and must be rejected at build time.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
BIN=${BIN:-$ROOT/blow}
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
cat >"$d/bad.x" <<'X'
class Bad {
    s: string
}

native c {
    /* BLOW_NATIVE_MARKER */
    #include <stdint.h>
    BlowSlice bad(void) { BlowSlice s = {0, 0, 1u}; return s; }
}

extern func bad(): slice Bad
print(bad().len())
X
if "$BIN" build --link "$d/bad.x" "$d/bad.neb" >/dev/null 2>"$d/err"; then
    echo "aggregate slice: unsupported layout was accepted"
    exit 1
fi
if ! grep -q "not fixed-layout" "$d/err"; then
    echo "aggregate slice: wrong failure"
    cat "$d/err"
    exit 1
fi
echo "ok      aggregate slice layout rejected"
