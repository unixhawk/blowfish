# 10. X syntax and semantics

This chapter is the language reference in narrative form: declarations,
statements, expressions, types, classes, enums, interfaces, errors and the
concurrency primitives. It describes what the implementation actually accepts,
not an aspirational grammar.

## 10.1 Lexical structure

X source is UTF-8. Tokens include:

- identifiers and keywords;
- integer literals: decimal, `0x`, `0b`, `0o`, with `_` separators;
- float literals;
- strings with escapes;
- comments: `//` to end of line, `/* ... */` block;
- operators and punctuation: `+ - * / % & | ^ ~ << >> == != < <= > >= && ||`,
  `=`, `+=` and friends, `. , : ; ( ) [ ] { }`, `..`, `..=`, `->`, `@`.

A byte-order mark at the start is ignored. CRLF is normalized. The lexer tracks
line, column, offset and length for every token.

## 10.2 Bindings

```x
val x = 1        // immutable binding
var y = 2        // mutable binding
const Z = 3      // constant binding
```

- `val` cannot be reassigned.
- `var` can.
- `const` is immutable and intended for compile-time values; the verifier
  treats it as immutable.

Type annotations are optional when inference can determine the type:

```x
val name: string = "x"
val total = 1 + 2       // i64
```

The verifier checks assignments against the declared or inferred type. Locals
may shadow builtins; duplicate declarations in the same scope are errors.

## 10.3 Functions

```x
func add(a: i64, b: i64): i64 = a + b

func greet(name: string): string {
    return "Hello, " + name
}
```

- A function has named parameters with optional types.
- The return type is optional; if absent, X infers it from `return` statements
  (or `nil` if there are none).
- A body is either a block or an expression after `=`.
- Calls use positional or named arguments:
  `Point(x: 1, y: 2)`.
- Recursion is allowed; the verifier and runtime bound depth.

Anonymous functions:

```x
val f = func(x: i64): i64 { return x * 2 }
val g = func(x: i64): i64 = x + 1
```

Closures capture by value. Assignment to a captured local is rejected, and
captures deeper than one lexical level are rejected.

## 10.4 Control flow

```x
if cond { ... } else if other { ... } else { ... }

while cond { ... }

for i in 0..10 { ... }       // exclusive
for i in 0..=10 { ... }      // inclusive
for x in list { ... }
for k, v in map { ... }

repeat {
    ...
} until cond

wait until cond
```

- `break` and `continue` work in loops.
- `wait until` lowers to a `yield` loop; it is cooperative, not a scheduler
  suspension.
- `for` over a range evaluates the bounds once; `for` over a list uses an index.

## 10.5 Expressions

Operators, from tighter to looser:

- field access `.`, indexing `[]`, calls `()`;
- unary `- ! ~`;
- multiplicative `* / %`;
- additive `+ -`;
- shifts `<< >>`;
- bitwise `&`, `^`, `|`;
- comparisons `< <= > >=`;
- equality `== !=`;
- logical `&&`, `||`;
- assignment (statement);
- `as` cast.

`&&` and `||` short-circuit. Evaluation is left-to-right. Integer arithmetic is
checked for fixed-width values; overflow throws a catchable runtime error.

String `+` concatenates. `==` compares string contents, not pointers.

## 10.6 Types

Base types:

- `bool`;
- `i8 i16 i32 i64`;
- `u8 u16 u32 u64`;
- `usize`;
- `f32 f64`;
- `string`.

Composite/type constructors:

- `list`, `map` (untyped element contents);
- `ptr T`, `slice T`;
- `channel`, `atom`, `Shared` (runtime handles);
- `any`.

Classes are named types. Enums are named types. Interfaces are contracts.

Fixed-width bounds are checked on initialization, assignment, parameters and
returns. `usize` is 64-bit on the host.

## 10.7 Casts

```x
val n = 300 as u8        // range-checked; may throw
val f = 7 as f32
val i = 3.9 as i64       // truncates toward zero
val p = q as ptr u32     // pointer element cast
```

Numeric casts:

- int↔int: range-checked against the destination;
- int→float: direct;
- float→int: truncation toward zero, rejecting NaN/inf/out-of-range;
- same type: identity.

Unsupported casts are rejected by the verifier. Pointer casts change the
element width of a pointer; they do not change the grant or offset.

## 10.8 Classes

```x
class Point {
    x: i64
    y: i64

    func length_squared(): i64 {
        return self.x * self.x + self.y * self.y
    }
}
```

- Fields are declared with `name: type`.
- Constructors use named or positional arguments:
  `Point(x: 1, y: 2)`.
- Methods receive `self` implicitly.
- `val p` prevents assigning `p = ...` and prevents writing fields; `var p`
  allows field writes.
- Classes use reference semantics: assignment copies the reference.
- A class can implement interfaces with `from I`.
- There is no inheritance.

Annotations:

- `@repr(C)` — fixed C-like layout for FFI;
- `@device` — a view over a grant or raw address, with volatile field access;
- `@volatile` — explicit volatile intent for device fields.

## 10.9 Enums

Simple enum:

```x
enum Color {
    Red
    Green
    Blue
}
```

Payload enum:

```x
enum Event {
    Tick(i64)
    Message(string)
    Stop
}
```

- Variants are constructed as `Color.Red` / `Event.Tick(1)`.
- `match` is exhaustive; the verifier reports missing variants.
- Variant patterns can bind payloads: `Tick(n)`.
- Nested patterns are supported: `Wrap(Num(n))`.
- Matching on an `any`/unknown-typed value accepts only `_` or literals.
- Runtime matching checks both enum and variant identity, not just the variant
  name.

## 10.10 Interfaces

```x
interface Named {
    func name(): string
}

class User from Named {
    n: string
    func name(): string = self.n
}
```

The verifier checks the class structurally: required methods, arity and return
types. Assignment to an interface type is allowed when the class satisfies it.
Dispatch is by method name at runtime. There is no vtable in the VM.

## 10.11 Pattern matching

```x
match value {
    Event.Tick(n) { print("tick", n) }
    Event.Message(s) { print(s) }
    Event.Stop { print("stop") }
    _ { print("other") }
}
```

Patterns:

- `_` wildcard;
- literals;
- variant patterns with nested sub-patterns;
- identifier binding.

Exhaustiveness is checked for statically known enums. A variant from another
enum is rejected.

## 10.12 Errors

```x
try {
    throw "boom"
} catch e {
    print("caught:", e)
}
```

- `throw` accepts a value (commonly a string).
- `catch` binds the thrown value.
- Unwinding releases locks and runs cleanup.
- Runtime range errors are catchable in the VM; VM faults are not.
- The AOT core currently rejects `try`/`throw`.

## 10.13 Pointers and slices

```x
val p = grant("uart0")        // byte pointer into a grant
raw {
    p.write(65)
    val q = p as ptr u32
    q.write(0x11223344)
    print(q.read())
    val s = q.as_slice(2)     // two u32 elements
    print(s.len(), s.read(0))
}
```

- A pointer has a grant, an offset, a generation and an element kind.
- `p + n`, `offset(n)` and `as_slice(n)` scale by the element width.
- Bounds and generation are checked.
- Access outside `raw` is rejected by the verifier.
- Slices have `len`, `read`, `write`, `ptr`, and typed element views.

## 10.14 Device classes

```x
@device class Uart {
    dr: u32
    fr: u32
}

raw {
    val u = Uart(0x40034000)
    u.dr = 65
    while (u.fr & (1 << 5)) != 0 {}
}
```

- A device class is a view over memory, not a heap object.
- Fields read/write at fixed offsets.
- Access is volatile from the VM’s perspective.
- Nested device fields become sub-views.
- Construction requires `raw`.

## 10.15 Concurrency syntax

```x
func work(n: i64): i64 = n * 2

val t = spawn work(21)
print(t.await())

val th = thread work(1)
print(th.join())

val ch = channel(4)
ch.send(1)
print(ch.recv())
ch.close()

val ch1 = channel(1)
val ch2 = channel(1)
val selected = select([ch1, {ch: ch2, send: 2}], 100)
```

- `spawn` creates cooperative tasks; `await` runs and caches the result.
- `thread` creates an OS thread; `join` returns a primitive/string result or an
  error.
- `channel(cap)` is buffered; `close` drains; `select` supports receive, send,
  default and timeout cases.
- `Shared(value)` is a mutex-protected cell with `get`, `set`, `add`, `lock`.
- `atom(value)` has `load`/`store` and explicit orderings.

## 10.16 What to remember

- X is statically checked where possible, with `any` as a dynamic escape.
- Evaluation is left-to-right and strict.
- Fixed-width arithmetic is checked.
- Classes are references; strings are immutable.
- Enums are exhaustive; nested patterns are supported.
- Interfaces are structural contracts, not inheritance.
- Pointers/slices/device access require `raw`.
- Tasks are cooperative; threads are isolated VMs.

Next: [the X compiler](11-x-compiler.md).
