# Blowfish — implementation practices (slice 2: AST + parser)

Status: research, December 2026.
Purpose: not to reinvent what Rust, Zig, Go, Clang and Elm have already
solved, and to know exactly what we are building in the next step.

---

## 1. Method

I consulted the official documentation (Rust Reference and rustc Dev Guide, the
Go spec and "Go: Under the Hood", Zig docs), the compiler literature
(Stanford CS143, surveys of compiler testing) and discussions from
practitioners (r/Compilers, Hacker News). For each decision I noted whether
there is consensus, disagreement or a lack of data.

How to read:

- ✅ consensus among the sources
- ⚠️ disagreement or trade-off
- ⛔ documented anti-pattern

---

## 2. Parser: hand-written, recursive descent

**Strong consensus.** Clang, Go, Rust, TypeScript, Swift and Lua have
hand-written parsers. The reasons that appear in all the sources:

| Reason | Detail |
|---|---|
| contextual diagnostics | the generated parser does not know what you were trying to write; the hand-written one does |
| maintenance | the code looks like the grammar; it is changed without fighting the tool |
| error recovery | you choose the synchronization points |
| zero dependencies | important for a C11 project without a complex build |

**Honest disagreement.** A recent HN comment argues that LLMs have changed the
calculations: generating a parser takes minutes, so writing it by hand is no
longer worth it. Our answer: the speed of generation does not solve the quality
of the diagnostics, which is exactly the reason we choose the hand-written
parser. We use AI as an accelerator, but the contract remains code reviewed by a
human.

**Decision:** recursive descent, one token of lookahead, `peek(2)` only where
the grammar requires it (`func` declaration vs. lambda, `native c {`).

**Expressions:** precedence climbing (Pratt), not a chain of functions per
level. The precedence table from `SPEC.md` §6.6 becomes a single data table,
not 8 nested functions.

---

## 3. AST: arena + indices, not scattered pointers

**Consensus in modern frontends:** rustc (HIR), Roslyn, rust-analyzer,
Carbon, SWC and Zig keep the nodes in a flat arena and refer to them through
32-bit indices.

| Encoding | The child is | You gain | You pay |
|---|---|---|---|
| pointers with ownership | `Box`/`unique_ptr` | obvious, recursive, quick to write | scattered allocations, a lifetime in every signature |
| **arena + indices** | `ExprId(u32)` | `Copy`, cheap side tables, serialization, no lifetimes | bounds check, untyped indices, silent dangling |
| flat / SoA | a range in a shared array | the least memory | cumbersome construction, hard debugging |

**The sources' recommendation for a first compiler:** tagged union, pointers
with ownership, no parent field, a span on every node, side tables for what
the passes compute. **The recommendation for a frontend that will grow**
(ours): arena + indices, because we want caching, serialization and separate
passes.

Our trade-off: **arena + typed indices (newtype), AoS layout at the
beginning**. SoA is added only if a profile shows it is worth it; the sources
warn that SoA pays for its ergonomics only in passes that read columns
selectively.

Rules that are not negotiable:

- **A span on every node**, placed mechanically at construction.
- **No pointers to the parent.** Whatever needs the parent uses a side
  table.
- **A single canonical form per construct.** If two encodings can
  represent the same program, a pass will handle it wrongly.
- **Desugaring at a clear boundary.** The parser does not normalize
  semantics; a separate lowering pass does that.
- **Intern the identifiers** at construction and compare by id.

---

## 4. Error recovery: panic mode, with rules

**Consensus:** the parser does not stop at the first error, but it does not
invent errors either. The dominant technique in hand-written parsers is panic
mode with hand-chosen synchronization sets.

Rules taken from the literature and from Go:

| Rule | Why |
|---|---|
| synchronization sets **chosen by hand**, not FOLLOW | FOLLOW is too wide; you resynchronize immediately and report the same error |
| `EOF` in every set | otherwise a missing brace at the end consumes the whole file |
| guarantee progress | if recovery consumes nothing, force a token |
| suppress duplicates at the same offset | eliminates most of the cascade reporting |
| a cap on consecutive errors | 10–20, then stop |
| do not report a valid token | detect before consuming the guilty token |
| repair only where it is unambiguous | commas and parentheses yes; operators, no |
| if you repaired, do not emit code | a "parse with errors" must not produce bytecode |

**Decision:** explicit sets per construct:

```
SYNC_DECL  = { use, const, val, var, func, fn, class, enum, interface,
               extern, native, pub, EOF }
SYNC_STMT  = { val, var, if, while, for, repeat, match, try, return,
               break, continue, throw, raw, spawn, wait, RBRACE, EOF }
SYNC_EXPR  = { COMMA, RPAREN, RBRACKET, RBRACE, NEWLINE, EOF }
```

---

## 5. Diagnostics: what Elm and Rust say

**Elm** showed that the difference does not come from the algorithm, but from
the UX:

- it shows the code exactly as the user wrote it, with line numbers;
- every message has a concrete hint;
- a color for the problem, blue as a separator between messages;
- context at the top, detail at the bottom, so that you can read just the first
  line.

**Rust** has a style guide that applies directly to us:

| rustc rule | Application to Blowfish |
|---|---|
| level, code, message, primary span, secondary spans, notes, help | the extended `BlowfishError` model |
| lowercase messages, without a final period | yes |
| the code and the identifiers in backticks | yes |
| the smallest span that describes the problem | yes |
| no duplicate messages for the same error | yes |
| "illegal" is forbidden; "invalid" or something specific | yes |
| `help` = what the user can do; `note` = the rest | clear separation |
| suggestions with a confidence level (applicability) | useful for `blow fix` |

**Caleb Meredith** adds the IDE-first perspective: messages must fit in a
tooltip, so one sentence; you do not repeat the information from the code, you
reference it.

**Decision:** we extend `BlowfishError` with:

```c
typedef enum { BLOW_SEV_ERROR, BLOW_SEV_WARNING, BLOW_SEV_NOTE } BlowSeverity;
typedef enum { BLOW_APPLY_MACHINE, BLOW_APPLY_MAYBE, BLOW_APPLY_MANUAL } BlowApplicability;

typedef struct {
    BlowSeverity      severity;
    const char       *code;        /* "E0101" */
    BlowfishSpan      primary;
    BlowfishSpan      secondary[2];
    const char       *message;     /* one sentence, lowercase */
    const char       *label;       /* the text under the span */
    const char       *help;        /* may be NULL */
    BlowApplicability applies;     /* for automatic fixes */
} BlowDiagnostic;
```

---

## 6. Testing: layers, not a single kind

The literature distinguishes seven layers; for slice 2 we need the first four.

| Layer | What it catches | In our case |
|---|---|---|
| unit | isolated contracts | parser functions on tokens |
| **golden** | any change of AST or message | `tests/parser/*.expected` |
| **round-trip** | printer/parser asymmetries | after we have `cube fmt` |
| **properties** | panic, invalid span, progress | the parser does not panic on arbitrary input |
| conformance | the real language | `tests/lang/*.x` |
| differential | two implementations | later |
| fuzzing | inputs you did not think of | after conformance |

Rules for goldens, from the sources:

- updating a golden is done **explicitly** and the diff is read;
- a missing golden is a failure, it is not created automatically;
- deterministic output: no absolute paths, no global counters, no
  nondeterministic order;
- do not over-specify: if every change of an internal name breaks the golden,
  nobody reads the diffs anymore.

**Decision:** `blow parse <file.x>` produces a stable dump, without memory
addresses. For errors, the tests expect `code + line + column + message`, not
the full colored text.

---

## 7. Performance and memory

| Practice | Source | In our case |
|---|---|---|
| one arena per phase | OriLang, rustc | parsing arena, freed after verification |
| allocation in bulk, not per node | all the sources | the arena |
| intern the strings | Senior Stack | identifier table |
| do not store absolute positions in shared nodes | Senior Stack | span relative to the chunk, offset in the chunk |
| measure before SoA | the sources | AoS until profiling |
| recursion limit | security | `max_depth` in the parser too, not only in the VM |

---

## 8. Confirmed anti-patterns

| Anti-pattern | Why |
|---|---|
| parser generator for a new language | poor diagnostics, fighting the tool |
| FOLLOW as a synchronization set | too wide, cascade of errors |
| reporting the next token | points at the wrong place |
| repair that accepts invalid input | you compile something that is not in the language |
| pointers to the parent in the AST | cycles, mutation, memory |
| two encodings for the same construct | invisible bugs in the passes |
| goldens updated without review | the test protects the bug |
| messages that repeat the code | noise; reference the span |

---

## 9. What we do concretely in slice 2

1. `src/ast.h/.c` — node arena, typed indices (`DeclId`, `StmtId`,
   `ExprId`, `TypeId`), a span on every node, no parent.
2. `src/parser.h/.c` — recursive descent + precedence climbing; `NEWLINE` as a
   separator; `skip_newlines()` only at the points allowed by the grammar.
3. Recovery: `SYNC_*` sets, duplicate suppression, a cap of 20 errors,
   `EOF` in all the sets.
4. `src/diag.h/.c` — `BlowDiagnostic` with primary/secondary span, `help`,
   `applicability`.
5. `blow parse <file.x>` — stable AST dump, plus the diagnostics on stderr.
6. `tests/parser/` — goldens for the AST and for the errors (code + position).
7. `tests/parser/errors/` — at least: missing brace, `val` without
   initialization, orphan `else`, `match` without braces, unterminated
   `native c`.

Implementation order: simple declarations (`val`, `var`, `const`, `func`) →
expressions → blocks and control → classes and enums → `match`/`try` → the
rest. At each step, a new golden.

---

## 10. Sources

- Rust Compiler Dev Guide — diagnostics:
  <https://rustc-dev-guide.rust-lang.org/diagnostics>
- Rust Blog — "Shape of errors to come":
  <https://blog.rust-lang.org/2016/08/10/Shape-of-errors-to-come/>
- Elm — "Compiler Errors for Humans":
  <https://elm-lang.org/news/compiler-errors-for-humans>
- Caleb Meredith — "Writing Good Compiler Error Messages":
  <https://calebmer.com/2019/07/01/writing-good-compiler-error-messages.html>
- Go: Under the Hood — parser and recovery:
  <https://golang.design/under-the-hood/en/part5toolchain/ch15compile/parse/>
- Stanford CS143 — error handling in recursive descent (PDF):
  <https://web.stanford.edu/class/archive/cs/cs143/cs143.1112/materials/lectures/lecture06.pdf>
- "Don’t Panic! Better, Fewer, Syntax Errors for LR Parsers":
  <https://arxiv.org/html/1804.07133v4>
- Error recovery in recursive descent (2026):
  <https://mercemay.com/articles/compilers/lexing-and-parsing/error-recovery-recursive-descent/>
- The design of AST nodes:
  <https://www.engineer-atlas.dev/compilers/learn/ast-node-design>
- Flat AST (SWC, inspired by Zig):
  <https://next.swc.rs/architecture/flat-ast>
- Arena + indices, SoA (OriLang):
  <https://ori-lang.com/docs/compiler-design/02-intermediate-representation/>
- "Flattening ASTs", Adrian Sampson:
  <https://www.cs.cornell.edu/~asampson/blog/flattening.html>
- Testing compilers (differential, round-trip, fuzzing):
  <https://viscosity.dev/book/chapters/097-testing-compilers-differential-round-trip-fuzzing-and-shrink/>
- Testing grammars:
  <https://syntaxir.dev/docs/guide/testing-grammars/>
- Golden-file testing:
  <https://kindatechnical.com/compiler-design/testing-debugging-and-fuzzing-your-compiler>
- r/Compilers — parser generator vs. handwritten:
  <https://www.reddit.com/r/Compilers/comments/1lyqgfu/parser_generator_or_a_handwritten_parser/>
- Hacker News — "Parser generators vs. handwritten parsers":
  <https://news.ycombinator.com/item?id=28258945>
- Hacker News — recursive descent and error messages:
  <https://news.ycombinator.com/item?id=31311218>
