#!/bin/sh
# Native C suite: extraction, sidecar linking, rejection of conflicting
# signatures, plus cwd/quoted-path/nil/libc-negative scripts.
for f in tests/native/*.x; do
    [ -e "$f" ] || continue
    exp="${f%.x}.expected"
    if [ ! -f "$exp" ]; then
        echo "MISSING $exp"
        fail=$((fail + 1))
        continue
    fi
    d=$(mktemp -d)
    if check_ok "$d/build" "$d/err" "$f (native c)" \
        "$BIN" build --link "$f" "$d/a.neb" &&
       [ -f "$d/a.native.c" ] &&
       [ -f "$d/a.native.so" ] &&
       grep -q 'BLOW_NATIVE_MARKER' "$d/a.native.c"; then
        ok "$f (native c)"
    else
        bad "$f (native c)"
        cat "$d/err"
    fi
    if check_ok "$d/out" "$d/err" "$f (native run)" \
        "$BIN" run "$d/a.neb"; then
        check_out "$f (native run)" "$exp" "$d/out"
    fi
    if [ -x "$RUNNER" ]; then
        if check_ok "$d/out2" "$d/err" "$f (native runner)" \
            "$RUNNER" run "$d/a.neb"; then
            check_out "$f (native runner)" "$exp" "$d/out2"
        fi
    else
        echo "MISSING $RUNNER"
        fail=$((fail + 1))
    fi
    rm -f "$d"/*
    rmdir "$d"
done

for f in tests/native/fail/*-E09*.x; do
    [ -e "$f" ] || continue
    d=$(mktemp -d)
    code=$(basename "$f" .x)
    code=${code#*-}
    if check_fail "$d/out" "$d/err" "$f (native link)" \
        "$BIN" build --link "$f" "$d/a.neb"; then
        if grep -q "\[$code\]" "$d/err"; then
            ok "$f (native link rejected: $code)"
        else
            bad "$f (missing $code)"
            cat "$d/err"
        fi
    fi
    rm -f "$d"/*
    rmdir "$d"
done

run_script "tests/native/02-cwd.sh" tests/native/02-cwd.sh
run_script "tests/native/03-quoted-path.sh" tests/native/03-quoted-path.sh
run_script "tests/native/04-nil-arg.sh" tests/native/04-nil-arg.sh
run_script "tests/native/05-libc-extern.sh" tests/native/05-libc-extern.sh
run_script "tests/native/06-slice-return.sh" tests/native/06-slice-return.sh
run_script "tests/native/09-agg-layout.sh" tests/native/09-agg-layout.sh
