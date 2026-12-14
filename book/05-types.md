# 5. Types, values and semantics

A type is a promise about a value. The promise has three parts: which values are
allowed, which operations are valid, and how the value is represented. This
chapter explains type systems, conversions, subtyping, generics, algebraic data
types, ownership and refinement — the ideas behind modern language design.

## 5.1 Values and representations

`42` is a value. In memory it may be:

- an 8-bit two’s-complement integer;
- a 32-bit little-endian integer;
- a 64-bit integer in a register;
- a pointer to a boxed object.

The source type determines the operations; the representation determines the
cost. A language may keep integers unboxed and strings boxed, or box everything.

X keeps primitives unboxed in `Value`: an integer is 64 bits, a float is a
`double`, a string is a pointer plus length, a list/map/class is a heap pointer.

### Fixed-width integers

An `i8` is not “a small int with automatic widening”. It is exactly 8 bits.
Adding two `i8` values may overflow; X checks ranges on initialization,
assignment, parameters and returns. A `u8` is unsigned, so `255 + 1` is out of
range.

The width matters for:

- hardware registers;
- file and network formats;
- native ABI;
- overflow behaviour.

## 5.2 Static vs dynamic typing

Static typing checks before execution. Dynamic typing checks during execution.

Static:

```x
val n: i64 = "hello"   // error before running
```

Dynamic:

```python
n = "hello"            # fine until an operation needs a number
```

Neither is inherently better. Static typing finds errors earlier and enables
optimization; dynamic typing is flexible and requires less ceremony. Gradual
typing combines them.

X is primarily static, with `any` for dynamically-typed values. `any` is not a
free escape: operations on `any` are checked at runtime.

## 5.3 Type inference

Inference reconstructs types from context:

```
val x = 1 + 2                 // i64
val s = "a" + "b"             // string
func f(n: i64) = n * 2        // return i64
```

Hindley–Milner inference is the classic algorithm for lambda calculus. Practical
languages restrict it: local inference, bidirectional checking, or explicit
annotations at boundaries.

X uses local inference plus a fixpoint for function/method return types. It
does not infer generic type parameters, because the language has no generics.

## 5.4 Subtyping and interfaces

Subtyping says: a value of type `S` can be used where `T` is expected. It can be
nominal (declared) or structural (shape-based).

X interfaces are structural on assignment: a class implements an interface if it
has the required methods with compatible arity and return types. Dispatch uses
the method name at runtime.

Interfaces are a contract, not inheritance. There is no class hierarchy; a
class can satisfy several interfaces independently.

### Variance

If `List<Cat>` is usable as `List<Animal>`, the list is covariant. That is unsound
for mutable lists: you could insert a dog into a list of cats. Languages
therefore use invariance for mutable containers, or restrict mutation.

## 5.5 Algebraic data types

An algebraic data type (ADT) is a sum of products:

```
enum Shape {
    Circle(f64)
    Rectangle(f64, f64)
    Empty
}
```

- **product**: a struct/class with several fields;
- **sum**: a value is one of several variants;
- **pattern matching**: inspect the variant and bind payloads.

X supports enums with payloads and exhaustive `match`. The compiler ensures
every variant is covered or a wildcard is present.

### Why exhaustiveness matters

If a new variant is added, an exhaustive match fails to compile until it handles
the new case. A non-exhaustive match silently falls through to a default, which
is how bugs survive refactors.

## 5.6 Null, option and errors

Tony Hoare called null his billion-dollar mistake. A null reference is a value
that claims to be a `T` but is not.

Alternatives:

- `Option<T>` / `Maybe<T>` — explicit presence;
- non-nullable references by default;
- `Result<T, E>` — success or error;
- exceptions — implicit error channel.

X has `nil` and `any`; it does not have a full `Option` type. The design accepts
this trade-off for a small language. The book is explicit about it: `nil` can
reach places a stronger type system would reject.

## 5.7 Ownership and borrowing

Ownership answers: who frees this value, and when?

Rust’s model:

- each value has one owner;
- moving transfers ownership;
- borrowing creates a reference with a lifetime;
- the compiler rejects use-after-move and dangling references.

X does not implement Rust-style borrowing. It uses value/reference semantics,
GC, and explicit sharing primitives. A future X could add lexical ownership, but
the book does not claim it today.

## 5.8 Refinement types

A refinement type narrows a base type with a predicate:

```
type Positive = { n: i64 | n > 0 }
type Index(len) = { i: usize | i < len }
```

A checker tries to prove the predicate at compile time. If it cannot, it inserts
a runtime check or rejects the program.

Examples of provable facts:

- `i < len` after `if i < len`;
- `x + 1 > x` for unsigned `x` if no overflow;
- array bounds in a loop with a known trip count.

Full refinement checking needs an SMT solver for complex arithmetic. X does not
have refinement types; Dust/X Lang design discusses them. The book distinguishes
what exists from what is planned.

## 5.9 Effects

An effect is something a function does besides returning a value: reading a
file, writing the network, using a clock, throwing.

A typed effect system puts effects in the signature:

```
func save(path: string) needs Fs, Clock fails IoError
```

Benefits:

- tests can substitute the filesystem or clock;
- the compiler knows which functions are pure;
- capabilities become explicit.

X has no effect system. Its `@device` and `raw` gates are a small capability
mechanism, not a general effect type.

## 5.10 Semantics: the fine print

Two programs can look identical and behave differently because of:

- integer overflow (wrap, trap, undefined);
- evaluation order;
- short-circuiting;
- equality (value vs reference);
- copying vs moving;
- float NaN and signed zero;
- string encoding;
- map iteration order.

X specifies:

- left-to-right evaluation;
- checked fixed-width ranges;
- short-circuit `&&`/`||`;
- insertion order for maps;
- value equality for primitives and strings, reference equality for classes;
- UTF-8 source, byte strings at runtime.

A language book that omits this fine print is incomplete. A language
implementation that does not test it is dangerous.

## 5.11 What to remember

- A type is a set of values plus operations plus representation.
- Static and dynamic typing are trade-offs, not moral positions.
- Inference reduces annotation noise but needs boundaries.
- Interfaces are contracts; inheritance is a different mechanism.
- ADTs model “one of several shapes”; exhaustiveness protects refactors.
- Null is a design choice with a cost.
- Ownership and GC are two answers to lifetime management.
- Refinement and effect types are powerful but require real checking.
- Semantics includes overflow, order, equality and iteration order.

Next: [compilers: the full pipeline](06-compilers.md).
