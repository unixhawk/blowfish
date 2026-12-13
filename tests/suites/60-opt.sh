#!/bin/sh
# Convolutions suite: BLOW_OPT_TRACE=1 must report work, and the optimized
# .neb must produce the same output as the source.
for f in tests/opt/*.x; do
    [ -e "$f" ] || continue
    exp="${f%.x}.expected"
    if [ ! -f "$exp" ]; then
        echo "MISSING $exp"
        fail=$((fail + 1))
        continue
    fi
    d=$(mktemp -d)
    if ! check_ok "$d/build" "$d/err" "$f (build)" \
        env BLOW_OPT_TRACE=1 "$BIN" build "$f" "$d/a.neb"; then
        rm -f "$d"/*
        rmdir "$d"
        continue
    fi
    if grep -Eq "folded=[1-9]|propagated=[1-9]|removed=[1-9]|threaded=[1-9]" \
        "$d/err"; then
        ok "$f (convolutions)"
    else
        bad "$f (nothing optimized)"
        cat "$d/err"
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
