#!/bin/sh
# Test driver for Blowfish. Every positive check requires exit status 0 and
# the expected stdout. Negative checks require a non-zero status. Sanitizer
# output is kept and a timeout is a failure, never a silent pass.
set -eu

BIN=${BIN:-./blow}
RUNNER=${RUNNER:-./blow-runner}
EMBED=${EMBED:-./blow-embed-test}
MCU=${MCU:-./blow-mcu-test}
TIMEOUT=${TIMEOUT:-60}
MCU_TIMEOUT=${MCU_TIMEOUT:-20}
ASAN=${ASAN:-0}
fail=0

if [ "$ASAN" = "1" ]; then
    ASAN_OPTIONS=${ASAN_OPTIONS:-halt_on_error=1:detect_leaks=1}
    export ASAN_OPTIONS
fi

# Runs a positive command. Keeps stdout in $1, stderr in $2. Returns 1 and
# records a failure on non-zero/timeout.
check_ok() {
    ck_out=$1
    ck_err=$2
    ck_label=$3
    shift 3
    set +e
    timeout "$TIMEOUT" "$@" >"$ck_out" 2>"$ck_err"
    ck_status=$?
    set -e
    if [ "$ck_status" -eq 0 ]; then
        return 0
    fi
    echo "FAIL    $ck_label (exit $ck_status)"
    cat "$ck_err"
    fail=1
    return 1
}

# Runs a command expected to fail. A timeout is a failure, not a rejection.
check_fail() {
    ck_out=$1
    ck_err=$2
    ck_label=$3
    shift 3
    set +e
    timeout "$TIMEOUT" "$@" >"$ck_out" 2>"$ck_err"
    ck_status=$?
    set -e
    if [ "$ck_status" -eq 124 ]; then
        echo "FAIL    $ck_label (timeout)"
        fail=1
        return 1
    fi
    if [ "$ck_status" -eq 0 ]; then
        echo "FAIL    $ck_label (accepted)"
        fail=1
        return 1
    fi
    return 0
}

# Positive stdout comparison.
check_out() {
    ck_label=$1
    ck_expected=$2
    ck_actual=$3
    if diff -u "$ck_expected" "$ck_actual" >/dev/null 2>&1; then
        echo "ok      $ck_label"
        return 0
    fi
    echo "FAIL    $ck_label"
    diff -u "$ck_expected" "$ck_actual" || true
    fail=1
    return 0
}

for f in tests/lexer/*.x; do
    [ -e "$f" ] || continue
    exp="${f%.x}.expected"
    if [ ! -f "$exp" ]; then
        echo "MISSING $exp"
        fail=1
        continue
    fi
    out=$(mktemp)
    err=$(mktemp)
    if check_ok "$out" "$err" "$f" "$BIN" lex "$f"; then
        check_out "$f" "$exp" "$out"
    fi
    rm -f "$out" "$err"
done

if [ -d tests/parser ]; then
    for f in tests/parser/*.x; do
        [ -e "$f" ] || continue
        exp="${f%.x}.expected"
        if [ ! -f "$exp" ]; then
            echo "MISSING $exp"
            fail=1
            continue
        fi
        out=$(mktemp)
        err=$(mktemp)
        if check_ok "$out" "$err" "$f" "$BIN" parse "$f"; then
            check_out "$f" "$exp" "$out"
        fi
        rm -f "$out" "$err"
    done
fi

if [ -d tests/parser/errors ]; then
    for f in tests/parser/errors/*.x; do
        [ -e "$f" ] || continue
        exp="${f%.x}.expected"
        if [ ! -f "$exp" ]; then
            echo "MISSING $exp"
            fail=1
            continue
        fi
        out=$(mktemp)
        err=$(mktemp)
        if check_fail "$out" "$err" "$f" "$BIN" parse "$f"; then
            check_out "$f" "$exp" "$err"
        fi
        rm -f "$out" "$err"
    done
fi

for f in tests/verify/*.x; do
    [ -e "$f" ] || continue
    exp="${f%.x}.expected"
    if [ ! -f "$exp" ]; then
        echo "MISSING $exp"
        fail=1
        continue
    fi
    out=$(mktemp)
    err=$(mktemp)
    if check_ok "$out" "$err" "$f" "$BIN" check "$f"; then
        check_out "$f" "$exp" "$err"
    fi
    rm -f "$out" "$err"
done

if [ -d tests/verify/errors ]; then
    for f in tests/verify/errors/*.x; do
        [ -e "$f" ] || continue
        exp="${f%.x}.expected"
        if [ ! -f "$exp" ]; then
            echo "MISSING $exp"
            fail=1
            continue
        fi
        out=$(mktemp)
        err=$(mktemp)
        if check_fail "$out" "$err" "$f" "$BIN" check "$f"; then
            check_out "$f" "$exp" "$err"
        fi
        rm -f "$out" "$err"
    done
fi

if [ -d tests/lang ]; then
    for f in tests/lang/*.x; do
        [ -e "$f" ] || continue
        exp="${f%.x}.expected"
        if [ ! -f "$exp" ]; then
            echo "MISSING $exp"
            fail=1
            continue
        fi
        out=$(mktemp)
        err=$(mktemp)
        if check_ok "$out" "$err" "$f" "$BIN" run "$f"; then
            check_out "$f" "$exp" "$out"
        fi
        rm -f "$out" "$err"
    done
fi

if [ -d tests/inline ]; then
    for f in tests/inline/*.x; do
        [ -e "$f" ] || continue
        exp="${f%.x}.expected"
        if [ ! -f "$exp" ]; then
            echo "MISSING $exp"
            fail=1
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
            echo "ok      $f (inlining)"
        else
            echo "FAIL    $f (nothing inlined)"
            fail=1
        fi
        if check_ok "$d/out" "$d/err" "$f (.neb)" "$BIN" run "$d/a.neb"; then
            check_out "$f (.neb)" "$exp" "$d/out"
        fi
        if check_ok "$d/srcout" "$d/err" "$f (source)" "$BIN" run "$f"; then
            if diff -u "$d/srcout" "$d/out" >/dev/null 2>&1; then
                echo "ok      $f (source == .neb)"
            else
                echo "FAIL    $f (source != .neb)"
                fail=1
            fi
        fi
        rm -f "$d"/*
        rmdir "$d"
    done
fi

if [ -d tests/opt ]; then
    for f in tests/opt/*.x; do
        [ -e "$f" ] || continue
        exp="${f%.x}.expected"
        if [ ! -f "$exp" ]; then
            echo "MISSING $exp"
            fail=1
            continue
        fi
        d=$(mktemp -d)
        if ! check_ok "$d/build" "$d/err" "$f (build)" \
            env BLOW_OPT_TRACE=1 "$BIN" build "$f" "$d/a.neb"; then
            rm -f "$d"/*
            rmdir "$d"
            continue
        fi
        if grep -Eq "folded=[1-9]|propagated=[1-9]|removed=[1-9]|threaded=[1-9]" "$d/err"; then
            echo "ok      $f (convolutions)"
        else
            echo "FAIL    $f (nothing optimized)"
            cat "$d/err"
            fail=1
        fi
        if check_ok "$d/out" "$d/err" "$f (.neb)" "$BIN" run "$d/a.neb"; then
            check_out "$f (.neb)" "$exp" "$d/out"
        fi
        if check_ok "$d/srcout" "$d/err" "$f (source)" "$BIN" run "$f"; then
            if diff -u "$d/srcout" "$d/out" >/dev/null 2>&1; then
                echo "ok      $f (source == .neb)"
            else
                echo "FAIL    $f (source != .neb)"
                fail=1
            fi
        fi
        rm -f "$d"/*
        rmdir "$d"
    done
fi

if [ -d tests/neb ]; then
    for f in tests/neb/*.x; do
        [ -e "$f" ] || continue
        exp="${f%.x}.expected"
        if [ ! -f "$exp" ]; then
            echo "MISSING $exp"
            fail=1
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
            echo "ok      $f (deterministic)"
        else
            echo "FAIL    $f (nondeterministic)"
            fail=1
        fi
        if [ -x "$RUNNER" ]; then
            if check_ok "$d/out2" "$d/err" "$f (runner)" \
                "$RUNNER" run "$d/a.neb"; then
                check_out "$f (runner)" "$exp" "$d/out2"
            fi
            if check_fail "$d/discard" "$d/err" "$f (runner source)" \
                "$RUNNER" run "$f"; then
                echo "ok      $f (runner rejects source)"
            fi
        else
            echo "MISSING $RUNNER"
            fail=1
        fi
        rm -f "$d"/*
        rmdir "$d"
    done
fi

if [ -d tests/native ]; then
    for f in tests/native/*.x; do
        [ -e "$f" ] || continue
        exp="${f%.x}.expected"
        if [ ! -f "$exp" ]; then
            echo "MISSING $exp"
            fail=1
            continue
        fi
        d=$(mktemp -d)
        if check_ok "$d/build" "$d/err" "$f (native c)" \
            "$BIN" build --link "$f" "$d/a.neb" &&
           [ -f "$d/a.native.c" ] &&
           [ -f "$d/a.native.so" ] &&
           grep -q 'BLOW_NATIVE_MARKER' "$d/a.native.c"; then
            echo "ok      $f (native c)"
        else
            echo "FAIL    $f (native c)"
            cat "$d/err"
            fail=1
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
            fail=1
        fi
        rm -f "$d"/*
        rmdir "$d"
    done
fi

if [ -d tests/native/fail ]; then
    for f in tests/native/fail/*-E09*.x; do
        [ -e "$f" ] || continue
        d=$(mktemp -d)
        code=$(basename "$f" .x)
        code=${code#*-}
        if check_fail "$d/out" "$d/err" "$f (native link)" \
            "$BIN" build --link "$f" "$d/a.neb"; then
            if grep -q "\[$code\]" "$d/err"; then
                echo "ok      $f (native link rejected: $code)"
            else
                echo "FAIL    $f (missing $code)"
                cat "$d/err"
                fail=1
            fi
        fi
        rm -f "$d"/*
        rmdir "$d"
    done
fi

if [ -x "$MCU" ]; then
    f=tests/mcu/01-core.x
    d=$(mktemp -d)
    if check_ok "$d/build" "$d/err" "$f (mcu build)" \
        "$BIN" build "$f" "$d/a.neb"; then
        set +e
        timeout "$MCU_TIMEOUT" "$MCU" "$d/a.neb" >"$d/out" 2>"$d/err"
        status=$?
        set -e
        if [ "$status" -eq 0 ]; then
            check_out "$f (mcu profile)" tests/mcu/01-core.expected "$d/out"
        else
            echo "FAIL    $f (mcu profile exit $status)"
            cat "$d/err"
            fail=1
        fi
    fi
    rm -f "$d"/*
    rmdir "$d"
else
    echo "MISSING $MCU"
    fail=1
fi

if [ -x "$MCU" ] && [ -d tests/mcu/fail ]; then
    for f in tests/mcu/fail/*.x; do
        [ -e "$f" ] || continue
        d=$(mktemp -d)
        if check_ok "$d/build" "$d/err" "$f (mcu build)" \
            "$BIN" build "$f" "$d/a.neb"; then
            set +e
            timeout "$MCU_TIMEOUT" "$MCU" "$d/a.neb" >"$d/out" 2>"$d/err"
            status=$?
            set -e
            if [ "$status" -eq 0 ]; then
                echo "FAIL    $f (mcu accepted)"
                fail=1
            elif [ "$status" -eq 124 ]; then
                echo "FAIL    $f (mcu timeout)"
                fail=1
            else
                echo "ok      $f (mcu rejected)"
            fi
        fi
        rm -f "$d"/*
        rmdir "$d"
    done
fi

if [ -x "$EMBED" ]; then
    tmp=$(mktemp)
    err=$(mktemp)
    if check_ok "$tmp" "$err" "tests/embed/01-host.c" "$EMBED"; then
        check_out "tests/embed/01-host.c" tests/embed/01-host.expected "$tmp"
    fi
    rm -f "$tmp" "$err"
else
    echo "MISSING $EMBED"
    fail=1
fi

tmp=$(mktemp)
err=$(mktemp)
if check_ok "$tmp" "$err" "gills memory trace" \
    env BLOW_MEM_TRACE=1 "$BIN" run tests/lang/09-gc.x; then
    if grep -q '\[gills\] exit used=' "$err"; then
        echo "ok      gills memory trace"
    else
        echo "FAIL    gills memory trace"
        fail=1
    fi
fi
rm -f "$tmp" "$err"

exit $fail
