#!/bin/sh
# .neb suite: deterministic build, VM execution, runner execution, runner
# rejection of source, and malformed loader fixtures.
for f in tests/neb/*.x; do
    [ -e "$f" ] || continue
    exp="${f%.x}.expected"
    if [ ! -f "$exp" ]; then
        echo "MISSING $exp"
        fail=$((fail + 1))
        continue
    fi
    d=$(mktemp -d)
    if ! check_ok "$d/build" "$d/err" "$f (build)" \
        "$BIN" build "$f" "$d/a.neb"; then
        rm -f "$d"/*
        rmdir "$d"
        continue
    fi
    if check_ok "$d/out" "$d/err" "$f (.neb)" "$BIN" run "$d/a.neb"; then
        check_out "$f (.neb)" "$exp" "$d/out"
    fi
    if check_ok "$d/build2" "$d/err" "$f (rebuild)" \
        "$BIN" build "$f" "$d/b.neb" && cmp -s "$d/a.neb" "$d/b.neb"; then
        ok "$f (deterministic)"
    else
        bad "$f (nondeterministic)"
    fi
    if [ -x "$RUNNER" ]; then
        if check_ok "$d/out2" "$d/err" "$f (runner)" \
            "$RUNNER" run "$d/a.neb"; then
            check_out "$f (runner)" "$exp" "$d/out2"
        fi
        if check_fail "$d/discard" "$d/err" "$f (runner source)" \
            "$RUNNER" run "$f"; then
            ok "$f (runner rejects source)"
        fi
    else
        echo "MISSING $RUNNER"
        fail=$((fail + 1))
    fi
    rm -f "$d"/*
    rmdir "$d"
done

# Malformed headers, truncated bodies, out-of-range operands and bad hashes.
run_script "tests/neb/02-malformed.sh" tests/neb/02-malformed.sh
