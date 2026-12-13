#!/bin/sh
# Lexer suite: `blow lex` output against the golden files.
golden_loop tests/lexer ok out "$BIN" lex
