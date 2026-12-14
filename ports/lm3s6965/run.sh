#!/bin/sh
# Runs the LM3S6965 image under QEMU and verifies the UART output.
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
QEMU=${QEMU:-qemu-system-arm}
ELF=${ELF:-$ROOT/build/mcu-qemu/blow-mcu.elf}

command -v "$QEMU" >/dev/null || {
    echo "qemu-system-arm not found"
    exit 1
}
[ -f "$ELF" ] || {
    echo "missing $ELF (run make mcu-qemu)"
    exit 1
}

out=$(mktemp)
err=$(mktemp)
trap 'rm -f "$out" "$err"' EXIT
timeout 3 "$QEMU" -M lm3s6965evb -nographic -kernel "$ELF" \
    >"$out" 2>"$err" || true
if ! grep -q "Hello, world!" "$out"; then
    echo "qemu: expected UART output not found"
    echo "--- stdout ---"
    cat "$out"
    echo "--- stderr ---"
    cat "$err"
    exit 1
fi
echo "ok      qemu lm3s6965 uart"
