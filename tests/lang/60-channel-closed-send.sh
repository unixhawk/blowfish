#!/bin/sh
# Sending on a closed channel is a runtime error, not a silent success.
set -eu
BIN=${BIN:-./blow}
src=tests/lang/fail/60-channel-closed-send.x
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
if "$BIN" run "$src" >/dev/null 2>"$d/err"; then
    echo "closed channel: send unexpectedly succeeded"
    exit 1
fi
if ! grep -q "send on a closed channel" "$d/err"; then
    echo "closed channel: wrong failure"
    cat "$d/err"
    exit 1
fi
echo "ok      closed channel send rejected"
