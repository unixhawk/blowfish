#!/bin/sh
# Test driver for Blowfish. Every positive check requires exit status 0 and
# the expected output. Negative checks require a non-zero status. Sanitizer
# output is kept and a timeout is a failure, never a silent pass.
#
# The suites live in tests/suites/*.sh and are sourced in name order. They use
# the helpers below. Standalone negative scripts run with the same BIN, RUNNER,
# MCU and ASAN environment, keep their own output and are counted separately
# from the golden checks.
set -eu

BIN=${BIN:-./blow}
RUNNER=${RUNNER:-./blow-runner}
EMBED=${EMBED:-./blow-embed-test}
MCU=${MCU:-./blow-mcu-test}
TIMEOUT=${TIMEOUT:-60}
MCU_TIMEOUT=${MCU_TIMEOUT:-20}
ASAN=${ASAN:-0}
checks=0
scripts=0
fail=0
export BIN RUNNER EMBED MCU ASAN

if [ "$ASAN" = "1" ]; then
    ASAN_OPTIONS=${ASAN_OPTIONS:-halt_on_error=1:detect_leaks=1}
    export ASAN_OPTIONS
fi

# Records a passing golden check.
ok() {
    echo "ok      $*"
    checks=$((checks + 1))
}

# Records a failing check. The final exit status depends on this counter.
bad() {
    echo "FAIL    $*"
    fail=$((fail + 1))
}

# Runs a positive command. Keeps stdout in $1, stderr in $2. Returns 1 on
# non-zero/timeout and counts a failure.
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
    bad "$ck_label (exit $ck_status)"
    cat "$ck_err"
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
        bad "$ck_label (timeout)"
        return 1
    fi
    if [ "$ck_status" -eq 0 ]; then
        bad "$ck_label (accepted)"
        return 1
    fi
    return 0
}

# Compares an expected file with the captured output and records the check.
check_out() {
    ck_label=$1
    ck_expected=$2
    ck_actual=$3
    if diff -u "$ck_expected" "$ck_actual" >/dev/null 2>&1; then
        ok "$ck_label"
        return 0
    fi
    bad "$ck_label"
    diff -u "$ck_expected" "$ck_actual" || true
    return 0
}

# Runs every *.x in one directory against <name>.expected.
#   golden_loop <dir> <ok|fail> <out|err> <command...>
# For `ok`, stdout is compared unless the stream is `err`. For `fail`, the
# command must exit non-zero and its stderr is compared.
golden_loop() {
    gl_dir=$1
    gl_mode=$2
    gl_stream=$3
    shift 3
    for f in "$gl_dir"/*.x; do
        [ -e "$f" ] || continue
        exp="${f%.x}.expected"
        if [ ! -f "$exp" ]; then
            echo "MISSING $exp"
            fail=$((fail + 1))
            continue
        fi
        out=$(mktemp)
        err=$(mktemp)
        if [ "$gl_mode" = fail ]; then
            if check_fail "$out" "$err" "$f" "$@" "$f"; then
                check_out "$f" "$exp" "$err"
            fi
        elif check_ok "$out" "$err" "$f" "$@" "$f"; then
            if [ "$gl_stream" = err ]; then
                check_out "$f" "$exp" "$err"
            else
                check_out "$f" "$exp" "$out"
            fi
        fi
        rm -f "$out" "$err"
    done
}

# Runs one standalone negative script. Its stdout is echoed and its `ok` lines
# are counted as script assertions; stderr is left untouched. A timeout or a
# non-zero exit is recorded as a failure. The function returns 0 so that one
# failing script cannot stop the remaining suites under `set -e`.
run_script() {
    rs_label=$1
    rs_path=$2
    rs_log=$(mktemp)
    set +e
    timeout "$TIMEOUT" sh "$rs_path" >"$rs_log"
    rs_status=$?
    set -e
    rs_ok=$(grep -c '^ok ' "$rs_log" 2>/dev/null || true)
    cat "$rs_log"
    rm -f "$rs_log"
    scripts=$((scripts + rs_ok))
    if [ "$rs_status" -eq 124 ]; then
        bad "$rs_label (timeout)"
    elif [ "$rs_status" -ne 0 ]; then
        bad "$rs_label (exit $rs_status)"
    fi
    return 0
}

for suite in tests/suites/*.sh; do
    [ -e "$suite" ] || continue
    . "$suite"
done

total=$((checks + scripts))
echo "TOTAL   $checks golden + $scripts script = $total checks, $fail failed"
if [ "$fail" -ne 0 ]; then
    exit 1
fi
exit 0
