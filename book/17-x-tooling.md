# 17. Tooling and the command line

A language is also its tools. This chapter documents the X/Blow CLI, the build
and test targets, the environment variables, and the workflow from a source file
to a running system.

## 17.1 The `blow` command

```sh
blow lex file.x          # print tokens
blow parse file.x        # print the AST
blow check file.x        # lex, parse, verify
blow run file.x          # compile and execute in the VM
blow build file.x out.neb
blow build --link file.x out.neb   # also build the native sidecar
blow run out.neb         # run bytecode without the parser
blow aot file.x out.c    # emit C99 for the AOT subset
blow aot --exe file.x app          # native executable via cc
```

`blow-runner run out.neb` is a smaller binary with the VM and loader only. It
refuses source files, which makes it suitable for deployment where the parser
is unnecessary.

The executable name is historical; the language/project is X.

## 17.2 Environment variables

| Variable | Effect |
|---|---|
| `BLOW_MAX_BYTES` | Gills heap limit |
| `BLOW_MEM_TRACE` | print heap stats at exit |
| `BLOW_GC_TRACE` | print GC cycles |
| `BLOW_TRACE` | print executed opcodes |
| `BLOW_OPT_TRACE` | print optimizer counts |
| `BLOW_INLINE_TRACE` | print inlined functions |
| `BLOW_NO_GC` | disable collection on the host |
| `BLOW_QUANTUM` | task instruction quantum |
| `BLOW_CC` | C compiler executable |

## 17.3 Make targets

```sh
make                 # blow + blow-runner
make test            # build tests and run the suite
make test-asan       # ASan + UBSan + LeakSanitizer
make mcu-arm         # Cortex-M0+ flash image
make mcu-qemu        # LM3S6965 QEMU image
make test-qemu       # run QEMU and check UART
```

The suite is split into `tests/suites/*.sh`; `tests/run.sh` is the driver.
Golden programs compare stdout; negative tests require non-zero exit and a
diagnostic; standalone scripts cover malformed bytecode, native sidecars, MCU
input limits and AOT.

## 17.4 The test host

The project is built and tested on a remote test host. `scripts/sync.sh` copies
the tree and runs make there:

```sh
BLOW_SSH_PASS=... bash scripts/sync.sh --build --test
```

The default remote path is `/research/sun-lang`. `--dry-run` shows what would
happen; `--delete` removes remote files not present locally and requires
`--yes`.

Credentials live in `TESTING.md`, which is gitignored and never committed.

## 17.5 Diagnostics

The CLI prints:

```
file.x:line:col: error[E0203]: message
    source line
    ^
    help: ...
```

Codes are stable for tests. A compiler error stops `run`/`build`; `check`
reports all errors up to the limit.

## 17.6 Bytecode inspection

`blow build` writes a deterministic `.neb`. The loader rejects bad magic,
version, checksum, indices, jump targets and truncated data. There is no
disassembler command yet; the book and the source table define the opcodes.

## 17.7 Native sidecars

`blow build --link file.x out.neb` writes:

- `out.native.c` — the extracted `native c` blocks and generated bridge;
- `out.native.so` — the sidecar shared object;
- `out.native.bridge.c` — the generated bridge source.

`blow run out.neb` loads the sidecar next to the bytecode. The ABI version is
checked; a mismatch asks for a rebuild.

## 17.8 Editor and build integration

Because `.neb` is deterministic, a build system can cache it. The CLI exits with
0 on success, 1 on compilation/runtime failure, 2 on usage/read errors. The
runner uses the same conventions.

## 17.9 What to remember

- `blow` compiles, runs, builds and emits AOT.
- `blow-runner` runs bytecode without the parser.
- Environment variables expose limits, traces and the compiler.
- Make targets cover host, sanitizers, ARM and QEMU.
- The test host is remote; `scripts/sync.sh` is the bridge.
- Diagnostics and exit codes are part of the interface.

Next: [testing, sanitizers and debugging](18-x-testing.md).
