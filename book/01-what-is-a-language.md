# 1. What is a programming language?

A programming language is a contract between a human and a machine. The human
writes a description of a computation; the machine executes it. Everything else
— syntax, types, compilers, virtual machines, garbage collectors — exists to
make that contract precise, checkable, or fast.

This chapter builds the vocabulary the rest of the book uses. It is deliberately
slow: if the difference between syntax and semantics, or between a compiler and
an interpreter, is fuzzy now, every later chapter will feel like magic.

## 1.1 Symbols with rules

A language has two halves:

- **syntax** — which sequences of symbols are valid;
- **semantics** — what those valid sequences mean.

Consider:

```
total = total + 1
```

The syntax says: identifier, equals, identifier, plus, integer literal. The
semantics says: read `total`, add one, store the result back. A different
language may spell it `total += 1`, `set total (+ total 1)`, or `total++`. The
meaning can be the same while the syntax is different.

A language without semantics is a file format. A language without syntax is a
wish.

### Grammar

Most languages describe syntax with a grammar. A tiny expression grammar looks
like this:

```
expr    := term (("+" | "-") term)*
term    := factor (("*" | "/") factor)*
factor  := NUMBER | IDENT | "(" expr ")"
```

The vertical bar means “or”, parentheses group, and `*` means “zero or more”.
A parser turns this grammar into a tree. The tree for `1 + 2 * 3` is:

```
    +
   / \
  1   *
     / \
    2   3
```

The shape encodes precedence: multiplication binds tighter than addition.

### Ambiguity

Natural languages tolerate ambiguity. Programming languages cannot. If `a - b -
c` could mean either `(a - b) - c` or `a - (b - c)`, two compilers could
disagree, and a program would have no single meaning. Grammars therefore make
associativity and precedence explicit, or require parentheses.

The same applies to evaluation order. If `f() + g()` may call `f` or `g` first,
programs that mutate shared state become unpredictable. X chooses left-to-right
evaluation and writes it down.

## 1.2 Syntax is not semantics

Two programs can have identical syntax trees and different meanings in different
languages:

```
x = x + 1
```

In a language with mutable variables, this updates a cell. In a language where
`=` means equality, it is a comparison. In a language with single assignment, it
is an error if `x` already exists.

This is why “I know C, so I know language Y” is only half true. The syntax may
look familiar while the semantics — copying, references, integer widths,
overflow, evaluation order — are different.

> **In plain words**
> Syntax is the spelling. Semantics is the meaning. A compiler is the editor
> that checks the spelling and translates the meaning.

## 1.3 Values, variables and bindings

A **value** is something a program manipulates: `42`, `true`, `"hello"`, a
list, a point, a function. A **variable** is a name for a storage location that
holds a value. A **binding** is the association between a name and a value or
location.

Languages differ in what assignment means:

- **value semantics** — assignment copies the value;
- **reference semantics** — assignment copies a reference to shared data;
- **move semantics** — assignment transfers ownership and invalidates the
  source.

X classes use reference semantics; primitives and strings are values. The
distinction matters when two variables appear to hold “the same” object.

### Lvalues and rvalues

An expression that can appear on the left of an assignment is an **lvalue**: it
denotes a location. `x` and `a[i]` are lvalues. `1 + 2` is an **rvalue**: it
denotes a value, not a place.

Not every language has this distinction, but every compiler does internally.
Lowering an assignment requires an address, not just a value.

## 1.4 Types

A type is a set of values plus the operations allowed on them. `i64` is a set of
64-bit signed integers with addition, comparison, bit operations. `string` is a
sequence of bytes with length and concatenation.

Types buy three things:

1. **Early errors.** `"hello" - 1` is rejected before it runs.
2. **Representation.** An `i64` occupies eight bytes; a `bool` can occupy one.
3. **Optimization.** If the compiler knows a value is an integer, it can use an
   integer instruction instead of a dynamic dispatch.

Languages place types on a spectrum:

| Style | When checked | Examples |
|---|---|---|
| static | before execution | C, Rust, X, Haskell |
| dynamic | at execution | Python, JavaScript, Ruby |
| gradual | both | TypeScript, Python annotations |

Static typing is not automatically safer. C is statically typed and still has
undefined behaviour. Safety comes from what the type system *proves*, not from
the presence of type annotations.

### Type inference

Writing every type is noisy. Inference recovers types from use:

```
val total = 1 + 2       // inferred i64
val name = "x"          // inferred string
```

X infers local types and return types. The verifier then checks uses against the
inferred type.

## 1.5 Compiled, interpreted, and everything between

A **compiler** translates a program ahead of time. An **interpreter** executes a
program directly. The boundary is blurrier than it sounds:

- a compiler may emit bytecode, which an interpreter executes;
- a VM may JIT-compile hot bytecode to machine code;
- an interpreter may build an AST and walk it;
- a compiler may emit C, and a C compiler finishes the job.

X has two execution paths:

- `.x` → parser → verifier → bytecode → VM;
- `.x` → parser → verifier → C99 → `cc` → native binary.

The first is portable and easy to instrument. The second is native and has no VM
at runtime. Both share the same front end and the same semantics.

### Why bytecode?

Bytecode is a compact instruction set for a virtual machine. It is easier to
generate than machine code, portable across CPUs, and easy to verify at load
time. The cost is an interpreter loop and a runtime representation of values.

### Why native code?

Native code removes the interpreter loop. The CPU executes the program directly,
and the C compiler handles register allocation, instruction selection and
calling conventions. The cost is a target-specific backend and a harder
debugging story.

## 1.6 Memory models

Every language has a memory model, even if it does not document one.

- **Stack** — automatic storage for locals and call frames. Fast, LIFO,
  lifetime tied to a function call.
- **Heap** — dynamically allocated storage. Flexible, slower, lifetime managed
  manually, by reference counting, or by a garbage collector.
- **Static/global** — storage for the whole program run.
- **Registers** — the fastest storage, managed by the compiler or the VM.

A language that says “you don’t need to think about memory” is still choosing a
model. A garbage collector is a memory model. Ownership is a memory model.
Manual `malloc`/`free` is a memory model.

X exposes several:

- a tracked heap (Gills) with optional GC;
- a no-GC profile for deterministic core/MCU code;
- host grants for external memory;
- pointers and slices with generation checks;
- a freestanding MCU profile with a static heap.

## 1.7 Evaluation strategies

How does a function receive its arguments?

- **call by value** — the caller passes a copy;
- **call by reference** — the caller passes an address;
- **call by name/need** — the callee evaluates the expression when needed
  (lazy evaluation);
- **call by move** — ownership is transferred.

X uses values for primitives and strings, references for classes, and explicit
moves only where the language defines them. There is no lazy evaluation.

### Strictness and side effects

In a strict language, arguments are evaluated before the call. In a lazy
language, they may never be evaluated. This changes when side effects happen:

```
print(next()) + print(next())
```

If `next` increments a counter, order and strictness decide the output. X is
strict and left-to-right, which makes the result reproducible.

## 1.8 Paradigms are not religions

Languages are often labelled imperative, object-oriented, functional, logic, or
dataflow. Real languages mix them:

- X has imperative statements, classes, closures, and pattern matching;
- Rust has imperative syntax with functional iterators;
- Python has objects, functions, and comprehensions.

The label tells you what the language makes easy, not what it forbids. When
reading a new language, ask:

1. What are the values?
2. How is memory managed?
3. How are errors represented?
4. What is evaluated when?
5. What can the compiler prove?

Those five questions explain more than any paradigm name.

## 1.9 Errors: exceptions, results, traps

A language must say what happens when an operation fails.

- **Exceptions** unwind the stack to a handler.
- **Result values** make failure explicit in the type.
- **Traps** stop the program immediately.
- **Undefined behaviour** lets the compiler assume failure cannot happen.

X has `throw`/`try`/`catch` for script-level errors, runtime traps for
unrecoverable VM errors, and range checks that throw a catchable runtime error.
The AOT core currently rejects exceptions, which is a documented limit, not a
silent change of semantics.

## 1.10 The cost of abstraction

Every abstraction has a lowering:

| Source concept | Typical lowering |
|---|---|
| variable | stack slot or register |
| function | call frame + jump |
| class | struct or map + method table |
| closure | function pointer + captured environment |
| list | array + length + capacity |
| string | bytes + length |
| `for` | index + branch |
| `match` | comparisons + jumps |
| exception | stack unwinding or status return |
| channel | queue + mutex + condition variable |

A good language makes the lowering predictable. A bad one hides a memory
allocation in every `+`. This book repeatedly asks: *what does this construct
turn into?*

## 1.11 What to remember

- Syntax is spelling; semantics is meaning.
- Values, variables and bindings are different things.
- Types are sets of values plus operations, not just annotations.
- Compilation and interpretation are a spectrum; X uses both.
- Every language has a memory model, whether it admits it or not.
- Evaluation order and strictness decide when side effects happen.
- Abstraction is only useful if you can explain its lowering.

Next: [from source to execution](02-source-to-execution.md).
