#!/bin/sh
# Verifier suite: accepted programs and rejected declarations on stderr.
golden_loop tests/verify ok err "$BIN" check
golden_loop tests/verify/errors fail err "$BIN" check
