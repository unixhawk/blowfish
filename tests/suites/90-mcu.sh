#!/bin/sh
# MCU core profile suite: the freestanding image must run the golden program,
# reject excluded opcodes, and report oversized input and runtime errors.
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
            bad "$f (mcu profile exit $status)"
            cat "$d/err"
        fi
    fi
    rm -f "$d"/*
    rmdir "$d"
else
    echo "MISSING $MCU"
    fail=$((fail + 1))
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
                bad "$f (mcu accepted)"
            elif [ "$status" -eq 124 ]; then
                bad "$f (mcu timeout)"
            else
                ok "$f (mcu rejected)"
            fi
        fi
        rm -f "$d"/*
        rmdir "$d"
    done
fi

if [ -x "$MCU" ]; then
    run_script "tests/mcu/02-input-too-large.sh" \
        tests/mcu/02-input-too-large.sh
    run_script "tests/mcu/03-runtime-error.sh" tests/mcu/03-runtime-error.sh
fi
