#!/bin/sh
# Inlining suite: each file is built with BLOW_INLINE_TRACE=1, the trace must
# report at least one inlined body, and source and .neb must agree.
for f in tests/inline/*.x; do
    [ -e "$f" ] || continue
    exp="${f%.x}.expected"
    if [ ! -f "$exp" ]; then
        echo "MISSING $exp"
        fail=$((fail + 1))
        continue
    fi
    d=$(mktemp -d)
    if ! check_ok "$d/build" "$d/err" "$f (build)" \
        env BLOW_INLINE_TRACE=1 "$BIN" build "$f" "$d/a.neb"; then
        rm -f "$d"/*
        rmdir "$d"
        continue
    fi
    if grep -q "inlined " "$d/err"; then
        ok "$f (inlining)"
    else
        bad "$f (nothing inlined)"
    fi
    if check_ok "$d/out" "$d/err" "$f (.neb)" "$BIN" run "$d/a.neb"; then
        check_out "$f (.neb)" "$exp" "$d/out"
    fi
    if check_ok "$d/srcout" "$d/err" "$f (source)" "$BIN" run "$f"; then
        if diff -u "$d/srcout" "$d/out" >/dev/null 2>&1; then
            ok "$f (source == .neb)"
        else
            bad "$f (source != .neb)"
        fi
    fi
    rm -f "$d"/*
    rmdir "$d"
done
