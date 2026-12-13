#!/bin/sh
# Executable language programs: stdout against the golden files.
golden_loop tests/lang ok out "$BIN" run
