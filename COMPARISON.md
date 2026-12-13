# Blowfish — coverage analysis against Rust, Zig and Go

Status: research, October 2026.
Purpose: identifying the real differences between Blowfish and the three
reference languages, with a verdict for each.

---

## 1. Method and caveat

Sources consulted: The Rust Reference and the Rust Book (generics, traits,
const generics), the Zig 0.17/0.18 documentation and guides (comptime,
allocators, error unions), Go 1.20–1.27 release notes (generics, range-over-func,
iterators, weak pointers).

**Honesty caveat.** "Complete coverage" is achievable at the level of
**language constructs**. It is not achievable at the level of the
**ecosystem**: crates.io, pkg.go.dev and the Zig standard library represent
decades of work. This document aims for parity in constructs and identifies the
places where we can be better, not where we can have more libraries.

How to read the verdicts:

- ✅ parity with at least one of the three
- ⚠️ real gap, to be closed
- ❌ consciously refused
- ⭐ we surpass the three

---

## 2. Matrix

### 2.1 Types

| Construct | Rust | Zig | Go | Blowfish | Verdict |
|---|---|---|---|---|---|
| parametric generics | ✅ | ✅ (comptime) | ✅ (1.18+) | ❌ | ⚠️ |
| const generics | ✅ | ✅ | ❌ | ❌ | ⚠️ |
| enums with data (ADT) | ✅ | ✅ (unions) | ❌ | ✅ | ✅ |
| exhaustive `match` | ✅ | ✅ | ❌ | ✅ | ✅ |
| interfaces | ✅ traits | ⚠️ manual | ✅ | ✅ (v0.2) | ✅ |
| inheritance | ❌ | ❌ | ❌ | ❌ | ❌ refused |
| classes with value semantics | ✅ | ✅ | ✅ | ⚠️ | ⚠️ |
| separate string vs bytes | ✅ | ✅ | ⚠️ | ⚠️ | ⚠️ |
| fixed-width integers | ✅ | ✅ | ⚠️ | ✅ | ✅ |
| local type inference | ✅ | ✅ | ✅ | ✅ | ✅ |
| pattern guards / or-patterns | ✅ | ✅ | ❌ | ⚠️ | ⚠️ |
| destructuring in `match` | ✅ | ✅ | ❌ | ⚠️ | ⚠️ |
| optional types (`?T`) | ✅ `Option` | ✅ | ❌ | ⚠️ `nil` | ⚠️ |
| operator overloading | ✅ | ❌ | ❌ | ❌ | ❌ refused |
| metaprogramming on types | ⚠️ | ✅ comptime | ⚠️ reflect | ❌ | ⚠️ |

**Main gap:** generics. Without them, `list` and `map` remain unparameterized,
`channel of T` does not exist, and generic algorithms are written with `any`
and `match`.

### 2.2 Memory

| Construct | Rust | Zig | Go | Blowfish | Verdict |
|---|---|---|---|---|---|
| GC | ❌ | ❌ | ✅ | ✅ host / arena MCU | ⭐ |
| ownership + borrow checker | ✅ | ❌ | ❌ | ❌ | ❌ refused |
| explicit allocator | ⚠️ | ✅ | ❌ | ✅ | ✅ |
| deterministic destruction | ✅ `Drop` | ✅ `defer` | ✅ `defer` | ⚠️ | ⚠️ |
| UAF / double free detection | ✅ compile time | ✅ debug allocator | ✅ GC | ✅ generations | ✅ |
| external memory with capabilities | ❌ | ❌ | ❌ | ✅ grants | ⭐ |
| zero-copy views | ✅ slices | ✅ slices | ✅ slices | ✅ `slice T` | ✅ |
| controllable layout | ✅ `repr(C)` | ✅ `extern` | ⚠️ | ✅ `@repr(C)` | ✅ |

**Main gap:** `defer`/`errdefer`. Without them, host resources (files, locks,
descriptors) are released manually in `catch`, which leads to leaks.

### 2.3 Concurrency

| Construct | Rust | Zig | Go | Blowfish | Verdict |
|---|---|---|---|---|---|
| cooperative tasks | ✅ async | ⚠️ in progress | ✅ goroutines | ✅ `spawn` | ⭐ deterministic |
| threads | ✅ | ✅ | ✅ | ✅ `thread` | ✅ |
| channels | ✅ | ⚠️ std | ✅ | ✅ | ✅ |
| `select` / race | ✅ | ❌ | ✅ | ⏸ | ⚠️ |
| shared state with a lock | ✅ | ✅ | ✅ | ✅ `Shared` | ✅ |
| atomics with ordering | ✅ | ✅ | ✅ | ✅ `atom` | ✅ |
| race detector | ✅ TSan | ❌ | ✅ | ❌ | ⚠️ |
| structured concurrency | ⚠️ scoped | ❌ | ✅ context | ⚠️ | ⚠️ |
| propagated cancellation | ✅ | ❌ | ✅ context | ⚠️ | ⚠️ |
| deterministic concurrency | ❌ | ❌ | ❌ | ✅ FIFO `spawn` | ⭐ |
| M:N scheduler | ⚠️ runtime | ❌ | ✅ | ⏸ reactor | ⚠️ |

**Main gap:** structured cancellation. `cancel()` on a task does not propagate
to children; a server needs a cancellation tree, like `context` in Go.

### 2.4 Errors

| Construct | Rust | Zig | Go | Blowfish | Verdict |
|---|---|---|---|---|---|
| exceptions | ❌ | ❌ | ❌ | ✅ | ✅ |
| errors as values | ✅ `Result` | ✅ error union | ✅ `error` | ✅ status at FFI | ✅ |
| short propagation | ✅ `?` | ✅ `try` | ❌ | ⚠️ | ⚠️ |
| cleanup on error | ✅ `Drop` | ✅ `errdefer` | ✅ `defer` | ⚠️ | ⚠️ |
| stable codes for machines | ❌ | ❌ | ❌ | ✅ `E0xxx` + JSON | ⭐ |

**Main gap:** a short propagation operator. `try { ... } catch { throw }` is
verbose compared to `?`.

### 2.5 Metaprogramming

| Construct | Rust | Zig | Go | Blowfish | Verdict |
|---|---|---|---|---|---|
| macros | ✅ | ❌ | ❌ | ❌ | ❌ refused |
| compile-time evaluation | ⚠️ `const fn` | ✅ comptime | ❌ | ⚠️ `constExpr` | ⚠️ |
| type reflection | ⚠️ | ✅ `@typeInfo` | ✅ `reflect` | ❌ | ⚠️ |
| derived serialization | ✅ serde | ✅ comptime | ✅ tags | ❌ | ⚠️ |
| code generation | ✅ proc macros | ✅ comptime | ❌ | ❌ | ❌ refused |

**Main gap:** limited `comptime`. Zig demonstrates that a single mechanism can
replace generics, macros, reflection and folding. We only have `constExpr` and
`size_of`.

### 2.6 Modules and packages

| Construct | Rust | Zig | Go | Blowfish | Verdict |
|---|---|---|---|---|---|
| modules | ✅ | ✅ | ✅ | ✅ `::` | ✅ |
| packages | ✅ Cargo | ✅ `build.zig.zon` | ✅ modules | ✅ `cube` | ✅ |
| lockfile | ✅ | ⚠️ | ✅ | ✅ `cubes.lock` | ✅ |
| workspaces | ✅ | ⚠️ | ✅ | ⏸ `[stack]` | ⚠️ |
| feature flags | ✅ | ✅ options | ⚠️ tags | ⏸ | ⚠️ |
| reproducible build | ⚠️ | ✅ | ✅ | ✅ | ✅ |
| signed artifacts | ❌ | ❌ | ❌ | ✅ planned | ⭐ |
| capability audit of dependencies | ❌ | ❌ | ❌ | ✅ `cube audit` | ⭐ |
| no build scripts | ❌ | ⚠️ | ✅ | ✅ | ✅ |

### 2.7 Tools

| Tool | Rust | Zig | Go | Blowfish | Verdict |
|---|---|---|---|---|---|
| formatter | ✅ rustfmt | ✅ `zig fmt` | ✅ gofmt | ⏸ `cube fmt` | ⚠️ |
| tests in the language | ✅ | ✅ | ✅ | ⚠️ external | ⚠️ |
| benchmark | ✅ criterion | ⚠️ | ✅ `B` | ⚠️ external | ⚠️ |
| generated documentation | ✅ rustdoc | ✅ autodoc | ✅ godoc | ⏸ | ⚠️ |
| LSP | ✅ | ✅ | ✅ | ❌ | ⚠️ |
| debugger | ✅ | ✅ | ✅ | ❌ | ⚠️ |
| profiler | ✅ | ✅ | ✅ pprof | ⚠️ step counter | ⚠️ |
| race detector | ✅ | ❌ | ✅ | ❌ | ⚠️ |
| package registry | ✅ | ❌ | ✅ | ⏸ Lattice | ⚠️ |

### 2.8 Interop and portability

| Construct | Rust | Zig | Go | Blowfish | Verdict |
|---|---|---|---|---|---|
| C FFI | ✅ | ✅ | ✅ cgo | ✅ `native c` | ⭐ inline |
| C++ | ⚠️ bindgen | ✅ | ❌ | ⚠️ through C | ⚠️ |
| cross-compile | ⚠️ | ⭐ | ✅ | ✅ profiles | ✅ |
| freestanding / `no_std` | ✅ | ✅ | ❌ | ✅ MCU | ⭐ |
| same language MCU → server | ❌ | ⚠️ | ❌ | ✅ | ⭐ |
| WASM | ✅ | ✅ | ✅ | ⏸ | ⚠️ |

### 2.9 Safety

| Aspect | Rust | Zig | Go | Blowfish | Verdict |
|---|---|---|---|---|---|
| memory safety | ⭐ compile time | ✅ safe modes | ✅ GC | ✅ runtime checks | ✅ |
| data races | ⭐ compile time | ❌ | ⚠️ detector | ✅ type rules | ✅ |
| escape hatch | `unsafe` | explicit | `unsafe` | `raw`, `native` | ✅ |
| sandbox | ❌ | ❌ | ❌ | ✅ Membrane | ⭐ |
| UB in normal code | ❌ | ✅ safe modes | ❌ | ✅ | ✅ |

---

## 3. Real gaps, with priority

### P0 — needed before "servers and games"

| # | Gap | Why it blocks | Phase |
|---|---|---|---|
| 1 | parametric generics | `list<T>`, `map<K,V>`, `channel of T`, algorithms | v0.2 |
| 2 | `defer` / `errdefer` | releasing host resources without leaks | v0.2 |
| 3 | pattern guards, or-patterns, destructuring | `match` becomes awkward for complex states | v0.2 |
| 4 | lazy iterators | pipelines without intermediate allocations | v0.3 |
| 5 | cancellation tree (`context`) | stopping a server and all its connections | v0.3 |

### P1 — productivity differentiators

| # | Gap | Phase |
|---|---|---|
| 6 | limited `comptime`: const eval + type reflection | v0.3 |
| 7 | `test` and `bench` blocks in the language | v0.3 |
| 8 | race detector (TSan on host) | v0.3 |
| 9 | profiler by sampling | v0.4 |
| 10 | JSON serialization through compile-time reflection | v0.4 |

### P2 — maturity

| # | Gap | Phase |
|---|---|---|
| 11 | LSP | v0.4 |
| 12 | debugger with DWARF | v0.5 |
| 13 | `cube doc` | v0.5 |
| 14 | feature flags | v0.5 |
| 15 | incremental build | v0.5 |

---

## 4. What we have and they do not

| Advantage | Detail | Competitor |
|---|---|---|
| deterministic concurrency | `spawn` with a FIFO queue, reproducible result | none |
| capabilities for memory | grants with regions, generations, permissions | none |
| dependency audit | `cube audit` shows the capabilities of the whole tree | none |
| signed artifacts | signed bytecode, verified at load time | none |
| same language on MCU and on server | profiles, not dialects | none |
| inline C without build scripts | `native c` + `extern func`, audited | none alike |
| diagnostics for machines | stable codes, span, JSON | none |
| sandbox through Membrane | host = kernel, script = process | embedded languages only |

---

## 5. What we will not try to beat

| Aspect | Reason |
|---|---|
| the size of the ecosystem | years of contributions; it is not a race we can win |
| Rust's compile-time safety | we ask for a different trade-off: no borrow checker, with arena and grants |
| the depth of C++ interop | through C is enough for our purpose |
| the maturity of the tools | we aim for functional parity, not years of polishing |
| the number of constructs | more does not mean better; Zig has 580 lines of grammar |

---

## 6. The definition of "better"

We do not count features. We win on seven axes, measurable:

1. **Determinism by default**, with real parallelism opt-in.
2. **Capabilities** for memory and hardware, not just for networking.
3. **Supply chain audit** at package level.
4. **The same language** from Cortex-M0 to server.
5. **Inline C** without build scripts.
6. **Structured diagnostics**, ready to be consumed by tools and agents.
7. **Sandbox** by construction, not by discipline.

On all the others (libraries, maturity, adoption) we are behind, and it is
correct to say so in the documentation.

---

## 7. Sources

- Rust Reference: generics, const generics, traits —
  <https://doc.rust-lang.org/reference/items/generics.html>,
  <https://doc.rust-lang.org/book/ch10-00-generics.html>
- Rust Project Goals, const generics (2026) —
  <https://goals.rust-lang.org/2026/const-generics.html>
- Zig overview and comptime —
  <https://ziglang.org/intro/overview>, <https://ziglang.org/documentation/master/>
- Zig 0.17, release notes (October 2026)
- Go 1.24 release notes — <https://go.dev/doc/go1.24>
- Go 1.25 release notes — <https://go.dev/doc/go1.25>
- Go range-over-func — <https://go.dev/blog/range-functions>
- Go 1.20–1.27, syntax changes (December 2026)
