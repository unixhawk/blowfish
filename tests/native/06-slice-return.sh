#!/bin/sh
# A host or native `slice u8`/`ptr u8` result is copied by the VM during the
# call. Invalid results must fail the host call instead of exposing foreign
# memory: a null pointer with a length, an oversized length, or a permission
# set without read. Runtime errors are not catchable in Blow, so each bad unit
# is run once and must exit non-zero with the expected message.
#
# Typed slices also reject a byte length that is not a whole element.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
BIN=${BIN:-$ROOT/blow}

d=$(mktemp -d)
cleanup() {
    rm -f "$d"/bad*.x "$d"/bad*.neb "$d"/bad*.native.c \
          "$d"/bad*.native.bridge.c "$d"/bad*.native.so
    rmdir "$d" 2>/dev/null || :
}
trap cleanup EXIT

probe() {
    name=$1
    want=$2
    "$BIN" build --link "$d/$name.x" "$d/$name.neb" >/dev/null
    set +e
    got=$("$BIN" run "$d/$name.neb" 2>&1 >/dev/null)
    status=$?
    set -e
    if [ "$status" -eq 0 ]; then
        echo "FAIL    slice result rejected: $name (exit 0)"
        exit 1
    fi
    if ! printf '%s\n' "$got" | grep -q "$want"; then
        echo "FAIL    slice result rejected: $name (no \"$want\")"
        printf 'stderr: %s\n' "$got"
        exit 1
    fi
    echo "ok      slice result rejected: $name"
}

cat >"$d/bad_null.x" <<'EOF'
native c {
    /* BLOW_NATIVE_MARKER */
    #include <stdint.h>

    BlowSlice bad_null(void) {
        BlowSlice s = {0, 4u, 1u};
        return s;
    }
}

extern func bad_null(): slice u8

print(bad_null().len())
EOF

cat >"$d/bad_big.x" <<'EOF'
native c {
    /* BLOW_NATIVE_MARKER */
    #include <stdint.h>

    BlowSlice bad_big(void) {
        static uint8_t b = 1;
        BlowSlice s = {&b, 16777217u, 1u};
        return s;
    }
}

extern func bad_big(): slice u8

print(bad_big().len())
EOF

cat >"$d/bad_perm.x" <<'EOF'
native c {
    /* BLOW_NATIVE_MARKER */
    #include <stdint.h>

    BlowSlice bad_perm(void) {
        static uint8_t b = 1;
        BlowSlice s = {&b, 1u, 0u};
        return s;
    }
}

extern func bad_perm(): slice u8

print(bad_perm().len())
EOF

cat >"$d/bad_partial.x" <<'EOF'
native c {
    /* BLOW_NATIVE_MARKER */
    #include <stdint.h>

    BlowSlice bad_partial(void) {
        static uint16_t v[2] = {1, 2};
        BlowSlice s = {(uint8_t *)v, 3u, 1u};
        return s;
    }
}

extern func bad_partial(): slice u16

print(bad_partial().len())
EOF

probe bad_null "host returned a null slice pointer"
probe bad_big "host returned an oversized slice"
probe bad_perm "host returned a slice that is not readable"
probe bad_partial "host returned a slice with a partial element"
