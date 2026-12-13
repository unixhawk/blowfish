#!/bin/sh
# --no-undefined lets libc satisfy an extern, so the loader must additionally
# check that the symbol resolves inside the native sidecar itself.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
BIN=${BIN:-$ROOT/blow}

d=$(mktemp -d)
cleanup() {
    rm -f "$d"/libc.x "$d"/a.neb "$d"/a.native.c \
          "$d"/a.native.bridge.c "$d"/a.native.so "$d"/err
    rmdir "$d" 2>/dev/null || :
}
trap cleanup EXIT

cat >"$d/libc.x" <<'EOF'
native c {
    static int blow_unused_probe(void) {
        return 0;
    }
}

extern func strlen(s: string): usize

print(strlen("abc"))
EOF

"$BIN" build --link "$d/libc.x" "$d/a.neb" >/dev/null
if "$BIN" run "$d/a.neb" >/dev/null 2>"$d/err"; then
    echo "FAIL    libc extern accepted"
    exit 1
fi
if ! grep -q "resolves outside" "$d/err"; then
    echo "FAIL    libc extern rejected without a diagnostic"
    cat "$d/err"
    exit 1
fi
echo "ok      libc extern rejected"
