#!/bin/sh
# Embedding suite: the C host program, then the Gills trace check.
if [ -x "$EMBED" ]; then
    tmp=$(mktemp)
    err=$(mktemp)
    if check_ok "$tmp" "$err" "tests/embed/01-host.c" "$EMBED"; then
        check_out "tests/embed/01-host.c" tests/embed/01-host.expected "$tmp"
    fi
    rm -f "$tmp" "$err"
else
    echo "MISSING $EMBED"
    fail=$((fail + 1))
fi

tmp=$(mktemp)
err=$(mktemp)
if check_ok "$tmp" "$err" "gills memory trace" \
    env BLOW_MEM_TRACE=1 "$BIN" run tests/lang/09-gc.x; then
    if grep -q '\[gills\] exit used=' "$err"; then
        ok "gills memory trace"
    else
        bad "gills memory trace"
    fi
fi
rm -f "$tmp" "$err"
