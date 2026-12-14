# Appendix C. CLI, environment and build reference

Everything you can run, every variable that changes behaviour, and the first
things to check when a command fails.

## C.1 Commands

| Command | Purpose |
|---|---|
| `blow lex file.x` | print the token stream |
| `blow parse file.x` | print the AST |
| `blow check file.x` | lex, parse and verify |
| `blow run file.x` | compile and execute |
| `blow build file.x out.neb` | serialize bytecode |
| `blow build --link file.x out.neb` | build and link the native sidecar |
| `blow run out.neb` | execute bytecode |
| `blow aot file.x out.c` | emit standalone C99 |
| `blow aot --exe file.x app` | emit C and compile a native binary |
| `blow-runner run out.neb` | run bytecode without lexer/parser |

Exit codes: `0` success, `1` compilation/runtime failure, `2` usage/read error.

## C.2 Environment

| Variable | Default | Effect |
|---|---|---|
| `BLOW_MAX_BYTES` | unlimited | Gills heap limit |
| `BLOW_MEM_TRACE` | off | print heap usage at exit |
| `BLOW_GC_TRACE` | off | print GC cycles |
| `BLOW_TRACE` | off | print executed opcodes |
| `BLOW_OPT_TRACE` | off | print optimizer counts |
| `BLOW_INLINE_TRACE` | off | print inlined functions |
| `BLOW_NO_GC` | off | disable collection on host |
| `BLOW_QUANTUM` | 1000 | task instruction quantum |
| `BLOW_CC` | `cc` | native compiler executable |

`BLOW_MAX_BYTES` applies to the aggregate thread budget, not to each heap
separately. `BLOW_NO_GC` is always on in the core/MCU profile.

## C.3 Make targets

| Target | Result |
|---|---|
| `make` | host `blow` and `blow-runner` |
| `make test` | build all test binaries and run the suite |
| `make test-asan` | ASan + UBSan + LeakSanitizer run |
| `make mcu-arm` | Cortex-M0+ RP2040 image |
| `make mcu-qemu` | LM3S6965 QEMU image |
| `make test-qemu` | run QEMU and check UART output |
| `make book` | build and serve the book on port 9797 |
| `make book-build` | generate static HTML in `build/book/` |

The test target builds `blow`, `blow-runner`, `blow-embed-test` and
`blow-mcu-test`.

## C.4 Remote testing

`scripts/sync.sh` copies the tree to the test host and runs make there:

```sh
BLOW_SSH_PASS=... bash scripts/sync.sh --build --test
BLOW_SSH_PASS=... bash scripts/sync.sh --dry-run
```

Defaults: `REMOTE_PATH=/research/sun-lang`. Credentials live in `TESTING.md`,
which is gitignored.

## C.5 Test layout

| Directory | Contents |
|---|---|
| `tests/lexer` | token tests |
| `tests/parser` | AST/parse tests |
| `tests/parser/errors` | syntax diagnostics |
| `tests/verify` | positive verifier tests |
| `tests/verify/errors` | negative diagnostics |
| `tests/lang` | executable programs |
| `tests/lang/fail` | programs used by negative scripts |
| `tests/inline` | inlining tests |
| `tests/opt` | optimizer tests |
| `tests/neb` | bytecode round-trip and malformed input |
| `tests/native` | native extraction/linking/slices |
| `tests/mcu` | core profile, limits, runtime errors |
| `tests/embed` | C embedding host |
| `tests/aot` | native AOT programs |
| `tests/suites` | harness split by suite |

`tests/run.sh` exports `BIN`, `RUNNER`, `EMBED`, `MCU`, `ASAN` and counts golden
and script assertions separately.

## C.6 Common failures

**`undefined reference` at link time** — a native symbol is missing or the
signature mismatches. Check `E0902`/`E0903`, `nm -D`, and the generated bridge.

**`unsupported .neb version`** — rebuild the bytecode with the current compiler.

**`checksum mismatch`** — the file is corrupt or truncated.

**`pointer refers to a revoked grant`** — the host revoked the grant or the VM
moved to a new generation.

**`send on a closed channel`** — the channel was closed; receivers drain, senders
fail.

**`thread failed`** — the child VM reported a runtime error; inspect its stderr.

**`gills limit exceeded`** — memory exhausted; raise `BLOW_MAX_BYTES`, reduce
allocation, or enable GC (host).

**QEMU prints nothing** — check the vector table, UART base, clock init and
`-nographic`; a crash before `main` produces no output.

**Book page 404** — run `make book` again; the server builds before serving.

## C.7 File names

- source: `.x`;
- bytecode: `.neb`;
- native extraction: `.native.c`;
- native bridge: `.native.bridge.c`;
- native sidecar: `.native.so`;
- AOT C: whatever you pass; `--exe` produces an executable.

## C.8 What to remember

- The CLI is the interface; exit codes matter.
- Environment variables expose limits, traces and the compiler.
- The test host is remote; `sync.sh` is the bridge.
- Failures usually belong to one layer; read the code and the stage.
- The book server is a developer convenience, not part of the language.
