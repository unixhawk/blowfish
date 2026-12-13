#!/bin/sh
# Runs the lexer tests: each tests/lexer/*.x has an .expected file next to it.
set -eu

BIN=${BIN:-./blow}
RUNNER=${RUNNER:-./blow-runner}
fail=0

for f in tests/lexer/*.x; do
    base=${f%.x}
    exp="$base.expected"

    if [ ! -f "$exp" ]; then
        echo "MISSING $exp"
        fail=1
        continue
    fi

    tmp=$(mktemp)
    if ! "$BIN" lex "$f" >"$tmp" 2>/dev/null; then
        echo "FAIL    $f (lexer error)"
        cat "$tmp"
        rm -f "$tmp"
        fail=1
        continue
    fi

    if diff -u "$exp" "$tmp" >/dev/null 2>&1; then
        echo "ok      $f"
    else
        echo "FAIL    $f"
        diff -u "$exp" "$tmp" || true
        fail=1
    fi
    rm -f "$tmp"
done

if [ -d tests/parser ]; then
    for f in tests/parser/*.x; do
        [ -e "$f" ] || continue
        base=${f%.x}
        exp="$base.expected"

        if [ ! -f "$exp" ]; then
            echo "MISSING $exp"
            fail=1
            continue
        fi

        tmp=$(mktemp)
        "$BIN" parse "$f" >"$tmp" 2>/dev/null || true

        if diff -u "$exp" "$tmp" >/dev/null 2>&1; then
            echo "ok      $f"
        else
            echo "FAIL    $f"
            diff -u "$exp" "$tmp" || true
            fail=1
        fi
        rm -f "$tmp"
    done
fi

if [ -d tests/parser/errors ]; then
    for f in tests/parser/errors/*.x; do
        [ -e "$f" ] || continue
        base=${f%.x}
        exp="$base.expected"

        if [ ! -f "$exp" ]; then
            echo "MISSING $exp"
            fail=1
            continue
        fi

        tmp=$(mktemp)
        "$BIN" parse "$f" >/dev/null 2>"$tmp" || true

        if diff -u "$exp" "$tmp" >/dev/null 2>&1; then
            echo "ok      $f"
        else
            echo "FAIL    $f"
            diff -u "$exp" "$tmp" || true
            fail=1
        fi
        rm -f "$tmp"
    done
fi

for d in tests/verify tests/verify/errors; do
    [ -d "$d" ] || continue
    for f in "$d"/*.x; do
        [ -e "$f" ] || continue
        base=${f%.x}
        exp="$base.expected"

        if [ ! -f "$exp" ]; then
            echo "MISSING $exp"
            fail=1
            continue
        fi

        tmp=$(mktemp)
        "$BIN" check "$f" >/dev/null 2>"$tmp" || true

        if diff -u "$exp" "$tmp" >/dev/null 2>&1; then
            echo "ok      $f"
        else
            echo "FAIL    $f"
            diff -u "$exp" "$tmp" || true
            fail=1
        fi
        rm -f "$tmp"
    done
done

if [ -d tests/lang ]; then
    for f in tests/lang/*.x; do
        [ -e "$f" ] || continue
        base=${f%.x}
        exp="$base.expected"

        if [ ! -f "$exp" ]; then
            echo "MISSING $exp"
            fail=1
            continue
        fi

        tmp=$(mktemp)
        "$BIN" run "$f" >"$tmp" 2>/dev/null || true

        if diff -u "$exp" "$tmp" >/dev/null 2>&1; then
            echo "ok      $f"
        else
            echo "FAIL    $f"
            diff -u "$exp" "$tmp" || true
            fail=1
        fi
        rm -f "$tmp"
    done
fi

if [ -d tests/inline ]; then
    for f in tests/inline/*.x; do
        [ -e "$f" ] || continue
        base=${f%.x}
        exp="$base.expected"

        if [ ! -f "$exp" ]; then
            echo "MISSING $exp"
            fail=1
            continue
        fi

        d=$(mktemp -d)
        neb="$d/a.neb"
        out="$d/out"
        srcout="$d/srcout"
        trace="$d/trace"

        if BLOW_INLINE_TRACE=1 "$BIN" build "$f" "$neb" >/dev/null 2>"$trace"; then
            if grep -q "inlined " "$trace"; then
                echo "ok      $f (inlining)"
            else
                echo "FAIL    $f (nothing inlined)"
                fail=1
            fi

            "$BIN" run "$neb" >"$out" 2>/dev/null || true
            "$BIN" run "$f" >"$srcout" 2>/dev/null || true

            if diff -u "$exp" "$out" >/dev/null 2>&1; then
                echo "ok      $f (.neb)"
            else
                echo "FAIL    $f (.neb)"
                diff -u "$exp" "$out" || true
                fail=1
            fi

            if diff -u "$srcout" "$out" >/dev/null 2>&1; then
                echo "ok      $f (source == .neb)"
            else
                echo "FAIL    $f (source != .neb)"
                fail=1
            fi
        else
            echo "FAIL    $f (build)"
            cat "$trace"
            fail=1
        fi

        rm -f "$neb" "$out" "$srcout" "$trace"
        rmdir "$d"
    done
fi

if [ -d tests/opt ]; then
    for f in tests/opt/*.x; do
        [ -e "$f" ] || continue
        base=${f%.x}
        exp="$base.expected"

        if [ ! -f "$exp" ]; then
            echo "MISSING $exp"
            fail=1
            continue
        fi

        d=$(mktemp -d)
        neb="$d/a.neb"
        out="$d/out"
        srcout="$d/srcout"
        trace="$d/trace"

        if BLOW_OPT_TRACE=1 "$BIN" build "$f" "$neb" >/dev/null 2>"$trace"; then
            if grep -Eq "folded=[1-9]|propagated=[1-9]|removed=[1-9]|threaded=[1-9]" "$trace"; then
                echo "ok      $f (convolutions)"
            else
                echo "FAIL    $f (nothing optimized)"
                cat "$trace"
                fail=1
            fi

            "$BIN" run "$neb" >"$out" 2>/dev/null || true
            "$BIN" run "$f" >"$srcout" 2>/dev/null || true

            if diff -u "$exp" "$out" >/dev/null 2>&1; then
                echo "ok      $f (.neb)"
            else
                echo "FAIL    $f (.neb)"
                diff -u "$exp" "$out" || true
                fail=1
            fi

            if diff -u "$srcout" "$out" >/dev/null 2>&1; then
                echo "ok      $f (source == .neb)"
            else
                echo "FAIL    $f (source != .neb)"
                fail=1
            fi
        else
            echo "FAIL    $f (build)"
            cat "$trace"
            fail=1
        fi

        rm -f "$neb" "$out" "$srcout" "$trace"
        rmdir "$d"
    done
fi

if [ -d tests/neb ]; then
    for f in tests/neb/*.x; do
        [ -e "$f" ] || continue
        base=${f%.x}
        exp="$base.expected"

        if [ ! -f "$exp" ]; then
            echo "MISSING $exp"
            fail=1
            continue
        fi

        d=$(mktemp -d)
        a="$d/a.neb"
        b="$d/b.neb"
        out="$d/out"
        out2="$d/out2"
        errf="$d/err"

        if ! "$BIN" build "$f" "$a" >/dev/null 2>"$errf"; then
            echo "FAIL    $f (build)"
            cat "$errf"
            fail=1
        else
            "$BIN" run "$a" >"$out" 2>/dev/null || true
            if diff -u "$exp" "$out" >/dev/null 2>&1; then
                echo "ok      $f (.neb)"
            else
                echo "FAIL    $f (.neb)"
                diff -u "$exp" "$out" || true
                fail=1
            fi

            if "$BIN" build "$f" "$b" >/dev/null 2>&1 && cmp -s "$a" "$b"; then
                echo "ok      $f (deterministic)"
            else
                echo "FAIL    $f (nondeterministic)"
                fail=1
            fi

            if [ -x "$RUNNER" ]; then
                "$RUNNER" run "$a" >"$out2" 2>/dev/null || true
                if diff -u "$exp" "$out2" >/dev/null 2>&1; then
                    echo "ok      $f (runner)"
                else
                    echo "FAIL    $f (runner)"
                    diff -u "$exp" "$out2" || true
                    fail=1
                fi

                if "$RUNNER" run "$f" >/dev/null 2>"$errf"; then
                    echo "FAIL    $f (runner accepted source)"
                    fail=1
                else
                    echo "ok      $f (runner rejects source)"
                fi
            else
                echo "MISSING $RUNNER"
                fail=1
            fi
        fi

        rm -f "$a" "$b" "$out" "$out2" "$errf"
        rmdir "$d"
    done
fi

if [ -d tests/native ]; then
    for f in tests/native/*.x; do
        [ -e "$f" ] || continue
        base=${f%.x}
        exp="$base.expected"
        d=$(mktemp -d)
        if [ ! -f "$exp" ]; then
            echo "MISSING $exp"
            fail=1
            rmdir "$d"
            continue
        fi
        if "$BIN" build --link "$f" "$d/a.neb" >/dev/null 2>"$d/err" &&
           [ -f "$d/a.native.c" ] &&
           [ -f "$d/a.native.so" ] &&
           grep -q 'BLOW_NATIVE_MARKER' "$d/a.native.c"; then
            echo "ok      $f (native c)"
        else
            echo "FAIL    $f (native c)"
            cat "$d/err"
            fail=1
        fi
        "$BIN" run "$d/a.neb" >"$d/out" 2>/dev/null || true
        if diff -u "$exp" "$d/out" >/dev/null 2>&1; then
            echo "ok      $f (native run)"
        else
            echo "FAIL    $f (native run)"
            diff -u "$exp" "$d/out" || true
            fail=1
        fi
        if [ -x "$RUNNER" ]; then
            "$RUNNER" run "$d/a.neb" >"$d/out2" 2>/dev/null || true
            if diff -u "$exp" "$d/out2" >/dev/null 2>&1; then
                echo "ok      $f (native runner)"
            else
                echo "FAIL    $f (native runner)"
                diff -u "$exp" "$d/out2" || true
                fail=1
            fi
        else
            echo "MISSING $RUNNER"
            fail=1
        fi
        rm -f "$d/a.neb" "$d/a.native.c" "$d/a.native.bridge.c" \
              "$d/a.native.so" "$d/out" "$d/out2" "$d/err"
        rmdir "$d"
    done
fi

if [ -d tests/native/fail ]; then
    for f in tests/native/fail/*-E09*.x; do
        [ -e "$f" ] || continue
        d=$(mktemp -d)
        code=$(basename "$f" .x)
        code=${code#*-}
        if "$BIN" build --link "$f" "$d/a.neb" >/dev/null 2>"$d/err"; then
            echo "FAIL    $f (native link accepted)"
            fail=1
        elif grep -q "\[$code\]" "$d/err"; then
            echo "ok      $f (native link rejected: $code)"
        else
            echo "FAIL    $f (missing $code)"
            cat "$d/err"
            fail=1
        fi
        rm -f "$d/a.neb" "$d/a.native.c" "$d/a.native.bridge.c" \
              "$d/a.native.so" "$d/err"
        rmdir "$d"
    done
fi

if [ -x ./blow-mcu-test ]; then
    f=tests/mcu/01-core.x
    d=$(mktemp -d)
    if "$BIN" build "$f" "$d/a.neb" >/dev/null 2>&1; then
        timeout 20 ./blow-mcu-test "$d/a.neb" >"$d/out" 2>/dev/null || true
        if diff -u tests/mcu/01-core.expected "$d/out" >/dev/null 2>&1; then
            echo "ok      $f (mcu profile)"
        else
            echo "FAIL    $f (mcu profile)"
            diff -u tests/mcu/01-core.expected "$d/out" || true
            fail=1
        fi
    else
        echo "FAIL    $f (mcu build)"
        fail=1
    fi
    rm -f "$d/a.neb" "$d/out"
    rmdir "$d"
fi

if [ -x ./blow-mcu-test ] && [ -d tests/mcu/fail ]; then
    for f in tests/mcu/fail/*.x; do
        [ -e "$f" ] || continue
        d=$(mktemp -d)
        if "$BIN" build "$f" "$d/a.neb" >/dev/null 2>&1; then
            if timeout 20 ./blow-mcu-test "$d/a.neb" >/dev/null 2>"$d/err"; then
                echo "FAIL    $f (mcu accepted)"
                fail=1
            else
                echo "ok      $f (mcu rejected)"
            fi
        else
            echo "FAIL    $f (mcu build)"
            fail=1
        fi
        rm -f "$d/a.neb" "$d/err"
        rmdir "$d"
    done
fi

if [ -x ./blow-embed-test ]; then
    tmp=$(mktemp)
    ./blow-embed-test >"$tmp" 2>/dev/null || true
    if diff -u tests/embed/01-host.expected "$tmp" >/dev/null 2>&1; then
        echo "ok      tests/embed/01-host.c"
    else
        echo "FAIL    tests/embed/01-host.c"
        diff -u tests/embed/01-host.expected "$tmp" || true
        fail=1
    fi
    rm -f "$tmp"
else
    echo "MISSING ./blow-embed-test"
    fail=1
fi

tmp=$(mktemp)
if BLOW_MEM_TRACE=1 "$BIN" run tests/lang/09-gc.x >/dev/null 2>"$tmp"; then
    if grep -q '\[gills\] exit used=' "$tmp"; then
        echo "ok      gills memory trace"
    else
        echo "FAIL    gills memory trace"
        fail=1
    fi
else
    echo "FAIL    gills memory trace (run)"
    fail=1
fi
rm -f "$tmp"

exit $fail
