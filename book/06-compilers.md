# 6. Compilers: the full pipeline

A compiler is a program that translates programs while preserving meaning. The
hard part is not “turning text into code”; it is deciding what “meaning” means,
and proving that each transformation preserves it.

This chapter walks a compiler from front end to back end, with the trade-offs
that shape real implementations.

## 6.1 Front end, middle end, back end

- **Front end:** lexer, parser, name resolution, type checking. It understands
  the source language.
- **Middle end:** intermediate representation, analyses, optimizations. It
  understands the program’s semantics.
- **Back end:** instruction selection, register allocation, scheduling, object
  emission. It understands the target.

Separating these lets one front end target several CPUs, and one back end serve
several languages. X’s front end feeds both the bytecode VM and the C99 AOT
backend.

## 6.2 Intermediate representations

An IR is a data structure between source and target. Common forms:

- **AST** — hierarchical, close to source;
- **three-address code** — `t1 = a + b`, one operation per instruction;
- **SSA** — each variable assigned once, with phi nodes at joins;
- **stack bytecode** — operands on a stack, compact and portable;
- **register bytecode** — operands name registers, fewer instructions;
- **control-flow graph** — basic blocks connected by edges.

X’s bytecode is stack-based. AOT emits structured C, which the C compiler
converts into its own SSA IR.

### Why SSA matters

SSA makes dataflow explicit: every use points to one definition. Optimizations
such as constant propagation, dead code elimination and register allocation
become graph problems. Most modern compilers use SSA internally.

## 6.3 Symbol tables and scopes

A symbol table maps names to declarations. Scopes form a tree or a stack. Each
entry records:

- name;
- kind (variable, function, type, field);
- type;
- storage (local slot, global index, register);
- visibility/lifetime.

Resolution walks outward. Duplicate detection happens on insertion. X keeps
separate scopes for locals, classes, enums and interfaces, then merges lookup
rules.

## 6.4 Type checking

A type checker assigns a type to every expression and checks compatibility. It
must handle:

- literals;
- variables;
- calls (arity, parameter types, return type);
- operators (numeric promotion, string concatenation);
- field/method access;
- assignment (mutability, compatibility);
- control flow (conditions are bool, returns match the signature);
- generics (unification, constraints);
- interfaces (structural or nominal).

X’s verifier is deliberately separate from lowering: it reports errors before
any bytecode exists.

### Bidirectional checking

Instead of inferring every type bottom-up, bidirectional checking pushes an
expected type down:

```
check(expr, expected)
infer(expr) -> type
```

This improves error messages and handles lambdas whose parameter types come from
context.

## 6.5 Lowering

Lowering removes source constructs:

| Source | Lowered form |
|---|---|
| `if` | conditional jump |
| `while` | loop label + conditional jump |
| `for x in a..b` | init, compare, body, increment |
| `match` | tag tests + jumps |
| `&&` | short-circuit branch |
| closure | function + captured environment |
| class | struct/map + method table |
| method call | direct call or dynamic dispatch |
| `@device` field | load/store at offset |
| fixed-width check | range comparison + trap |

A good lowering is *explicit*: after it, there are no hidden semantics. X’s
bytecode exposes stack effects and jumps; the VM does not guess.

## 6.6 Optimization

Optimizations are semantics-preserving rewrites. Categories:

- **local:** constant folding, strength reduction, copy propagation;
- **global:** dead code elimination, common subexpression elimination, loop
  invariant hoisting;
- **interprocedural:** inlining, devirtualization, escape analysis;
- **machine-specific:** instruction selection, peephole, scheduling.

### Correctness first

Every optimization must preserve:

- observable results;
- traps and exceptions;
- allocation behaviour if the language exposes it;
- volatile/MMIO access order;
- concurrency semantics.

Folding `x / 0` into a trap at compile time is allowed only if the language says
the expression always traps. Reordering a volatile read is never allowed.

### The optimizer’s enemy: undefined behaviour

C compilers exploit undefined behaviour aggressively. A signed overflow may let
the optimizer assume a loop terminates. Languages that want predictable
behaviour must define overflow (wrap or trap) or check it. X checks fixed-width
ranges and folds only when safe.

## 6.7 Register allocation

The back end maps an unbounded set of virtual registers to a finite set of
machine registers. Values that do not fit are spilled to the stack.

Graph-coloring allocators build an interference graph: two values interfere if
they are live at the same time. Coloring the graph with `k` colors (registers)
gives an assignment; spills handle the rest.

Linear-scan allocators are simpler and faster, often used in JITs.

## 6.8 Instruction selection

The compiler chooses target instructions for IR operations. A single IR add may
map to `add`, `lea`, or a vector instruction, depending on types and context.
Instruction selection is often done with pattern matching over a DAG.

## 6.9 Calling conventions and ABI

The ABI defines:

- argument passing (registers/stack);
- return values;
- stack alignment;
- callee-saved registers;
- struct layout;
- name mangling;
- exception unwinding.

X’s native sidecar ABI uses `BlowSlice`, `BlowfishValue` and a function table.
The MCU port uses the ARM EABI. The C99 AOT path delegates the ABI to `cc`.

## 6.10 Linking

A linker combines object files:

1. resolve symbols;
2. merge sections (`.text`, `.data`, `.bss`, `.rodata`);
3. assign addresses;
4. apply relocations;
5. write an executable or shared library.

Static linking copies code into the executable. Dynamic linking leaves symbols
for the loader. X’s native sidecar is a shared object loaded with `dlopen`.

## 6.11 Bootstrapping

How do you compile a compiler written in its own language? You need an existing
compiler for the first version. Options:

- write the first compiler in C/Rust/another language, then self-host;
- use a smaller subset to compile the full compiler;
- use a staged bootstrap with fixed points.

X is written in C11. A future self-hosted X compiler would need a bootstrap path
and a reproducible build.

## 6.12 Testing a compiler

A compiler needs more than unit tests:

- golden tests: source + expected output;
- negative tests: invalid source + expected diagnostic;
- round-trip tests: parse → print → parse;
- differential tests: compare two backends;
- fuzzing: random inputs must not crash;
- sanitizers: memory and undefined behaviour;
- property tests: optimizations preserve results.

X’s suite is a mix of golden programs, verifier errors, bytecode round-trips,
native sidecars, MCU images, AOT programs, ASan runs and QEMU execution.

## 6.13 What to remember

- Front end understands source; back end understands the target; IR connects
  them.
- SSA makes dataflow explicit and enables optimizations.
- Lowering removes high-level constructs.
- Optimizations must preserve traps, side effects and volatile access.
- Register allocation maps virtual registers to physical ones.
- The ABI is part of correctness.
- Linking and loading are stages, not details.
- A compiler is tested with golden, negative, differential and fuzz tests.

Next: [bytecode: a portable instruction set](07-bytecode.md).
