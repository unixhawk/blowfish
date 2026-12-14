# 2. From source to execution

A source file is text. A CPU executes instructions. Between them is a pipeline
that turns one into the other. This chapter walks the pipeline end to end, using
X and a conventional C toolchain as examples.

The goal is not to memorize stage names. It is to know *where* a bug belongs:
in the lexer, the parser, the verifier, the optimizer, the backend, the linker,
or the runtime.

## 2.1 The pipeline at a glance

```
characters
   │ lexer
   ▼
tokens
   │ parser
   ▼
syntax tree (AST)
   │ name resolution
   ▼
symbols + scopes
   │ type checking
   ▼
typed tree
   │ lowering
   ▼
bytecode or intermediate representation
   │ optimization
   ▼
optimized IR
   │ code generation
   ▼
assembly / object file / bytecode file
   │ assembler + linker + loader
   ▼
running process
```

Not every language has every stage. A tree-walking interpreter may skip
lowering and code generation. A JIT may postpone code generation until runtime.
The concepts remain.

## 2.2 Characters, encodings and the lexer

A source file is a sequence of bytes. The lexer turns it into tokens while
tracking line and column numbers for diagnostics.

Tokens have kinds and payloads:

```
int_literal   42
ident         total
plus          +
newline       \n
```

The lexer answers questions such as:

- Is `0x2A` one token or three?
- Does `"a\n"` contain a newline or two characters?
- Is `//` a comment or two division operators?
- Does a byte-order mark at the start matter?

X supports decimal, hexadecimal, binary and octal integers, escaped strings,
raw strings, comments, and Unicode source text. The lexer also handles `@`
annotations, `..` ranges, `->`? and the rest of the punctuation.

> **Gotcha**
> A lexer error must stop the pipeline with a real diagnostic. If the lexer
> silently skips an invalid character, the parser reports a confusing error
> later.

### Positions

Every token carries a span: line, column, byte offset and length. Spans survive
into the AST, the diagnostics and the bytecode debug information. Without them,
a compiler can only say “something is wrong somewhere”.

## 2.3 The parser and the AST

The parser consumes tokens and builds an abstract syntax tree. “Abstract” means
it keeps meaning and drops noise: parentheses that only group are gone, but the
tree shape preserves precedence.

A function declaration becomes a node with a name, parameters, a return type,
and a body. A block becomes a list of statements. An expression becomes a tree
of operators and operands.

Parsers are usually one of:

- recursive descent, hand-written, easy to read and extend;
- Pratt parsers for expression precedence;
- generated from a grammar (Yacc, ANTLR, Menhir);
- combinator parsers.

X uses hand-written recursive descent with a Pratt-style expression parser.
This keeps error messages under our control.

### Error recovery

A parser that stops at the first error is easy. A parser that reports several
useful errors is better. X limits errors (default 20), synchronizes at statement
boundaries, and never loops forever on a bad token.

### Ambiguity in practice

`f(x)` can be a function call, a cast, a macro invocation or a constructor.
`x < y > z` can be a comparison or generic syntax. The parser needs context.
X resolves this with explicit grammar rules and annotations rather than a
preprocessor.

## 2.4 Name resolution and scopes

The tree still contains identifiers as text. Name resolution maps each
identifier to a declaration: a local, a parameter, a global, a function, a
class, an enum, a builtin.

Scopes form a stack:

```
global
  function
    block
      nested block
```

A name lookup walks from the innermost scope outward. Shadowing happens when an
inner declaration hides an outer one. X reports duplicate declarations in the
same scope and lets locals shadow builtins; the rule is written in the verifier.

### Why resolution is separate from parsing

`x` is syntactically identical whether it is a local, a global or a type. Only
the symbol table knows. Keeping resolution separate keeps the parser small and
the error messages precise.

## 2.5 Type checking and verification

The verifier walks the AST with scopes and types. It checks:

- every name exists;
- calls have the right arity;
- operators receive compatible types;
- fields and methods exist;
- `match` is exhaustive for enums;
- `val`/`const` are not assigned;
- pointer access is inside `raw`;
- casts are legal;
- device constructors are inside `raw`;
- classes used as fixed layouts have valid fields.

Type checking is not just “does this compile”. It produces facts the optimizer
and the backend can trust: an `i64` addition can use an integer instruction; a
`match` on an enum can lower to tag comparisons; a field offset is stable.

### Inference

Inference fills in missing types. X infers local types from initializers and
function return types from `return` statements. Inference is a fixpoint: a
function may call another function declared later, so return types are refined
until stable.

### Diagnostics

A diagnostic has a code (`E0203`), a span, a message, and optionally a help
line. Good diagnostics answer:

1. what is wrong;
2. where;
3. what the compiler expected;
4. how to fix it.

## 2.6 Lowering

Lowering translates the typed AST into a simpler representation with explicit
control flow: jumps, calls, stack operations. High-level constructs disappear:

- `for` becomes initialization, condition, body, increment, jump;
- `match` becomes tag tests and jumps;
- `&&`/`||` become conditional jumps;
- short lambdas become closures;
- `@device` field access becomes a load/store at an offset.

X lowers to bytecode. The AOT backend lowers the AST directly to C99, but the
same semantic decisions apply.

### Why an IR?

An IR makes optimization and code generation manageable. Instead of matching
every AST shape in every backend, the backend sees a small instruction set. X’s
bytecode is its IR; the C backend uses a structured subset of C as its IR.

## 2.7 Optimization

Optimization rewrites the IR while preserving observable behaviour. X’s
Convolutions include:

- constant folding (`2 + 3` → `5`);
- constant propagation (replace a local with a known constant);
- dead code elimination (remove code after `halt`/`jump`/`return`);
- jump threading (jump directly to the final target);
- inlining of small functions and methods.

Optimizations must respect traps and side effects. Folding `1 / 0` is wrong;
folding `x + 0` is safe only if overflow cannot occur. X guards folding with
range checks and disables transformations that would change error behaviour.

## 2.8 Code generation

Code generation turns the IR into target instructions.

- **Bytecode backend:** emit opcodes and operands into a chunk, serialize to
  `.neb`.
- **C backend:** emit C functions, expressions, structs, and a small runtime.
- **Native backend:** select instructions, allocate registers, emit assembly,
  assemble and link.

Code generation must respect the target ABI: argument registers, stack
alignment, return values, callee-saved registers. The C compiler handles this
for the AOT backend; the bytecode VM defines its own calling convention.

## 2.9 Assembling, linking and loading

A native toolchain produces an object file, then a linker combines objects and
libraries into an executable.

- **Assembler:** turns assembly text into machine code and relocations.
- **Linker:** resolves symbols, lays out sections, applies relocations.
- **Loader:** maps the executable into memory, sets up the stack, jumps to the
  entry point.
- **Dynamic linker:** resolves shared-library symbols at load time.

X’s AOT path emits C, so `cc` performs all of these steps. X’s MCU path emits a
static ELF with a linker script, no libc and no dynamic loader.

> **Gotcha**
> “It compiles” does not mean “it links”. A missing symbol, a wrong ABI, or a
> duplicate definition appears at link time, not at parse time.

## 2.10 The runtime

The runtime supports the generated code: allocation, GC, exceptions, threads,
channels, I/O, startup and shutdown.

In X, the VM is the runtime. In AOT, the generated C plus libc is the runtime
for the supported subset. On MCU, the runtime is a static heap, a tiny formatter
and board drivers.

## 2.11 A bug’s journey

Suppose a program prints the wrong value. Where do you look?

1. **Lexer:** did `123abc` become `123` and `abc`?
2. **Parser:** did precedence build the wrong tree?
3. **Verifier:** did it accept a type mismatch?
4. **Lowering:** did `for` increment too early?
5. **Optimizer:** did it fold an expression with a side effect?
6. **Backend:** did it emit the wrong opcode or C operator?
7. **Runtime:** did GC collect a live value?
8. **ABI:** did a function receive arguments in the wrong registers?

A compiler engineer learns to bisect the pipeline: dump the tokens, dump the
AST, dump the bytecode, run without optimization, run under sanitizers.

## 2.12 What to remember

- The pipeline is a sequence of representations, each with a purpose.
- Spans make errors actionable.
- Name resolution and type checking are separate from parsing.
- Lowering removes high-level constructs.
- Optimizations must preserve traps and side effects.
- Code generation depends on the ABI.
- Linking and loading are part of the story, not an afterthought.
- Debug by dumping the intermediate representation where the bug appears.

Next: [assembly, registers and the machine](03-assembly.md).
