#!/bin/sh
# The generated wrapper must reject nil for a typed native parameter instead of
# letting the native function read an uninitialized union member. The Blow
# verifier rejects nil for i64 arguments, so this drives the wrapper directly.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
BIN=${BIN:-$ROOT/blow}
CC=${CC:-cc}

d=$(mktemp -d)
cleanup() {
    rm -f "$d"/nil.x "$d"/a.neb "$d"/a.native.c "$d"/a.native.bridge.c \
          "$d"/a.native.so "$d"/drv.c "$d"/drv
    rmdir "$d" 2>/dev/null || :
}
trap cleanup EXIT

cat >"$d/nil.x" <<'EOF'
native c {
    #include <stdint.h>
    int64_t nil_probe(int64_t v) {
        return v + 1;
    }
}

extern func nil_probe(v: i64): i64

print(nil_probe(1))
EOF

"$BIN" build --link "$d/nil.x" "$d/a.neb" >/dev/null
[ -f "$d/a.native.bridge.c" ]

cat >"$d/drv.c" <<'EOF'
#include "a.native.bridge.c"

int main(void) {
    BlowValue a[1];
    BlowValue r;
    a[0].kind = BLOW_VAL_NIL;
    return blow_wrap_nil_probe(a, 1, &r, 0) == 6 ? 0 : 1;
}
EOF

"$CC" -I"$d" -o "$d/drv" "$d/drv.c" -lm
"$d/drv"
echo "ok      nil rejected for typed native parameter"
