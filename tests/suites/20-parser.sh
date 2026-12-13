#!/bin/sh
# Parser suite: AST dumps and rejected syntax.
golden_loop tests/parser ok out "$BIN" parse
golden_loop tests/parser/errors fail err "$BIN" parse
