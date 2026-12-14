#!/bin/sh
# Executable language programs: stdout against the golden files.
golden_loop tests/lang ok out "$BIN" run

# Thread heaps share one Gills budget.
run_script "tests/lang/59-thread-budget.sh" tests/lang/59-thread-budget.sh
run_script "tests/lang/60-channel-closed-send.sh" tests/lang/60-channel-closed-send.sh
run_script "tests/lang/66-nogc.sh" tests/lang/66-nogc.sh
