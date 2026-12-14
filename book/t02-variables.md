# 0.3 Variables: names for values

A program without names is a pile of numbers. Variables are how you give a value
a name, a type, a place to live, and a rule about whether it may change. This is
the longest chapter in Part 0 because almost every bug a beginner meets is a
misunderstanding about one of those four things.

## 0.3.1 Why we need names

Suppose you want to compute the price of three books at 12 units each, plus a
shipping fee of 5:

```x
print(3 * 12 + 5)
```

The program works, but it explains nothing. What is `3`? What is `12`? If the
price changes, which number do you edit? If you need the subtotal later, you have
to compute it again.

With names:

```x
var price = 12
var quantity = 3
var shipping = 5
var total = price * quantity + shipping

print("total:", total)
```

Now the program states its assumptions. Changing the price is one edit. Printing
the subtotal is easy. A name is a handle on a value, and a good name is a tiny
piece of documentation that the compiler can check.

> **In plain words.** A variable is a labelled box. The label is the name, the
> contents are the value, the shape of the box is the type, and `val` or `var`
> says whether you are allowed to put a different value in the box.

## 0.3.2 A variable is more than a box

The box metaphor is useful but incomplete. A variable has six aspects:

| Aspect | Question it answers | Example |
|---|---|---|
| name | what do I call it? | `total` |
| value | what is inside right now? | `41` |
| type | what kind of value can it hold? | `i64` |
| location | where does it live? | a slot in the current stack frame |
| mutability | may the value be replaced? | `var` yes, `val` no |
| scope | where is the name visible? | until the end of the block |

All six matter. Two variables can hold the same value and behave differently
because one is mutable and the other is not. Two variables can have the same name
and be different variables because they live in different scopes.

X requires every variable to be initialised when it is declared. There is no
“empty box” state. This removes a whole class of bugs: you can never read a
variable that has never been assigned.

## 0.3.3 The three declarations

X has three ways to introduce a variable-like name.

```x
val name = "Ada"          // immutable binding, type inferred
var score = 0             // mutable binding, type inferred
const LIMIT: i64 = 100    // immutable constant, explicit type required
```

### `val`: a name fixed to a value

`val` introduces an **immutable binding**. The name cannot be rebound to a
different value.

```x
val pi = 3.14159
print(pi)

// pi = 3.0   // error E0207: cannot assign to immutable binding `pi`
```

Use `val` by default. Most values in a program are computed once and then read.
Declaring them immutable tells the reader “this name will not change”, and the
verifier enforces it.

### `var`: a name that can be rebound

`var` introduces a **mutable binding**. The name can be assigned a new value of
the same type.

```x
var score = 0
print(score)

score = 10
score = score + 5
print(score)
```

Output:

```text
0
15
```

Use `var` for state that genuinely changes: counters, accumulators, the current
element in a loop, a value being built step by step.

### `const`: a named constant

`const` is an immutable binding with two extra rules: it requires an explicit
type, and it is intended for values that are fixed for the whole program.

```x
const MAX_PLAYERS: i64 = 8
const GREETING: string = "hello"

print(MAX_PLAYERS, GREETING)
```

`const` cannot be reassigned, just like `val`. The explicit type prevents a
surprise such as `const RATE = 0.1` becoming a `f64` when you wanted a fixed-point
integer. It also documents the interface of the constant.

> **Gotcha.** `const` is not a preprocessor macro. It is a normal binding that
> the verifier treats as immutable. Do not expect textual substitution or
> conditional compilation.

### Which one should I use?

Start with `val`. Switch to `var` only when the value must change. Use `const`
for a named value that is part of the program's rules and should never change:
limits, fixed speeds, port numbers, protocol constants.

A useful habit:

- `val` for inputs and computed results;
- `var` for accumulators and state machines;
- `const` for magic numbers with a name.

## 0.3.4 Assignment is not equality

This is the single most common beginner confusion.

```x
var x = 1
x = 2
```

The first line declares `x` and puts `1` in it. The second line **assigns** `2`
to `x`. It does not ask whether `x` equals `2`; it makes it so. The old value `1`
is gone.

Equality is a different operator:

```x
var x = 1
print(x == 1)
print(x == 2)
```

Output:

```text
true
false
```

- `=` means “store the right-hand value into the left-hand name”.
- `==` means “compare the two values and produce a boolean”.

In X, assignment is a **statement**, not an expression. You cannot write
`val y = (x = 2)`. You cannot use `=` inside an `if` condition by accident. This
is deliberate: the compiler turns a classic C bug into a syntax error.

```x
if x = 2 {        // invalid: assignment is not an expression
    print("no")
}
```

The correct test is:

```x
if x == 2 {
    print("yes")
}
```

> **Gotcha.** Read `x = x + 1` as “the new x is the old x plus one”, not as a
> mathematical equation. In mathematics, `x = x + 1` is false for every number.
> In programming, it is an instruction to update a box.

### Compound assignment

X also has shorthand for common updates:

```x
var x = 10
x += 5      // x = x + 5
x -= 3      // x = x - 3
x *= 2      // x = x * 2
x /= 4      // x = x / 4
x %= 3      // x = x % 3
print(x)
```

There are also bitwise forms: `&=`, `|=`, `^=`, `<<=`, `>>=`. They are explained
with numbers in chapter 0.4.

Compound assignment is still assignment. It requires a mutable binding and it
type-checks the result exactly like the long form.

## 0.3.5 Types: inferred or written down

X can usually infer the type from the initial value.

```x
val count = 3          // i64
val ratio = 0.5        // f64
val name = "Ada"       // string
val ready = true       // bool
val scores = [10, 20]  // list
val ages = { ana: 9 }  // map
```

You can also write the type explicitly:

```x
val count: i64 = 3
val small: u8 = 200
val ratio: f32 = 0.5
val name: string = "Ada"
```

Why write a type when inference works? Three reasons:

1. **You want a specific width.** `val x = 3` is `i64`; `val x: u8 = 3` is one
   byte and range-checked to 0–255.
2. **You want the reader to see the contract.** A function parameter or a class
   field almost always has an explicit type.
3. **You want the error earlier.** An explicit annotation makes a wrong
   initialiser fail at the declaration, close to the mistake.

The default integer type is `i64`. The default float type is `f64`. Chapter 0.4
explains widths, ranges and overflow.

### The type is fixed at declaration

Once a variable has a type, it keeps that type. You can change the value, but not
the kind of value.

```x
var x = 1        // x is i64
x = 2            // fine
x = 3.5          // error E0203: expected i64, got f64
x = "three"      // error E0203: expected i64, got string
```

If you need a different type, declare a different variable, or convert the value
explicitly with `as`:

```x
var x = 1
var y = x as f64
print(y)
```

### No uninitialised variables

This is not allowed:

```x
var x          // error: expected `=`
```

Every declaration needs an initial value. The reason is simple: a variable with
no value forces every read to consider “what if it was never set?”. X removes
that question at the cost of one line.

## 0.3.6 Scope: where a name exists

A **scope** is the region of the program where a name is visible. X has block
scope: a name declared inside `{ ... }` exists from its declaration to the
closing `}`.

```x
var outer = 1

{
    var inner = 2
    print(outer, inner)   // both visible
}

print(outer)              // visible
// print(inner)           // error E0201: undefined name `inner`
```

The inner block can see names from the outer block. The outer block cannot see
names from the inner block. This is one-way visibility.

### Shadowing

A nested block may declare a name that already exists outside. The inner
declaration **shadows** the outer one for the rest of that block.

```x
var x = 1

{
    var x = 2
    print("inner:", x)
}

print("outer:", x)
```

Output:

```text
inner: 2
outer: 1
```

The two `x` variables are different boxes. Changing the inner one does not touch
the outer one. When the inner block ends, the outer `x` is visible again.

Shadowing is legal, but use it sparingly. A shadowed name can make a function
look as if it updates a value when it actually updates a different one. If you
find yourself shadowing often, rename one of the variables.

### Duplicate declarations in the same scope

You cannot declare the same name twice in the same block.

```x
val x = 1
val x = 2    // error E0209: duplicate declaration of `x`
```

This is different from shadowing. Shadowing crosses a block boundary; a duplicate
is in the same scope.

### Top-level and function scopes

Names declared at the top level of a file are **globals**. They are visible to
functions declared in the same file, and they live until the program exits.

```x
var total = 0

func add(n: i64) {
    total = total + n
}

add(5)
add(7)
print(total)      // 12
```

A function's parameters and local variables live in the function's own scope.
They disappear when the function returns. Inside the function, a local with the
same name as a global shadows the global.

```x
var total = 100

func demo() {
    var total = 1
    print(total)     // 1, the local
}

demo()
print(total)         // 100, the global
```

Chapter 0.8 explains function scopes and the call stack in detail.

> **Gotcha.** A block does not create a new copy of a global. Assignment to a
> global inside a function changes the one global. This is useful, but it also
> means a function can have effects that are not visible in its parameter list.
> Prefer returning values over mutating globals when you can.

## 0.3.7 Lifetime: when a value exists

Scope is about names. Lifetime is about storage.

- A **local variable** is created when its declaration executes and destroyed
  when its block ends. In the VM it lives in the current call frame.
- A **global variable** is created when the top-level declaration executes and
  lives until the program exits.
- A **heap object** (a list, map, string built at run time, class instance) lives
  as long as something can reach it. The garbage collector reclaims it later.

You do not call `free` in X. The VM tracks reachable objects. This does not mean
memory is unlimited: a program that keeps growing a list forever will eventually
hit the memory limit.

```x
func make_list(): list {
    var xs = [1, 2, 3]
    return xs
}

var kept = make_list()
print(kept)
```

The local `xs` disappears when `make_list` returns, but the list it refers to is
returned and remains reachable through `kept`. The collector will not reclaim it
while `kept` can still use it.

> **In plain words.** Scope decides which names you can type. Lifetime decides
> which values still exist in memory. They are related, but not the same.

## 0.3.8 Naming rules and naming style

An identifier:

- starts with a letter or `_`;
- continues with letters, digits or `_`;
- is case-sensitive;
- cannot be a keyword such as `if`, `while`, `class`, `val`, `var`.

These are valid:

```x
val name = "Ada"
val _hidden = 1
val player2_score = 10
```

These are not:

```x
val 2player = 1       // starts with a digit
val player-score = 1  // hyphen is subtraction
val class = 1         // keyword
```

Style is not enforced by the compiler, but consistency makes code readable:

- `snake_case` for variables and functions: `total_price`, `read_sensor`.
- `UPPER_SNAKE_CASE` for constants: `MAX_PLAYERS`, `UART_BASE`.
- `PascalCase` for classes, enums and interfaces: `Point`, `TrafficLight`.
- Descriptive names over short ones: `remaining_attempts` beats `n`, unless `n`
  is genuinely a count in a tiny local loop.
- Boolean names read as questions: `is_ready`, `has_items`, `can_retry`.
- Avoid names that differ only by case or by one letter.

A good name answers “what does this value mean?”, not “what type is it?”.
`user_count` is better than `integer`; `total_cents` is better than `money2`.

## 0.3.9 Value semantics and reference semantics

This is the part where beginners are most often surprised. X has both.

### Numbers, booleans and strings behave like values

```x
var a = 10
var b = a
b = 20
print(a, b)
```

Output:

```text
10 20
```

Changing `b` does not change `a`. Each variable has its own value.

Strings are immutable, so they behave like values too:

```x
var a = "hello"
var b = a
b = b + "!"
print(a, b)
```

Output:

```text
hello hello!
```

The concatenation creates a new string. `a` still refers to the old one. You
cannot change a character inside an existing X string; you build a new string.

### Lists, maps and class instances behave like references

```x
val a = [1, 2]
val b = a
b.push(3)
print(a)
print(b)
```

Output:

```text
[1, 2, 3]
[1, 2, 3]
```

`a` and `b` are two names for the same list. `push` changes the list, and both
names see the change. Assignment copied the reference, not the contents.

The same is true for maps:

```x
val a = { x: 1 }
val b = a
b["y"] = 2
print(a)
```

Output:

```text
{x: 1, y: 2}
```

Classes follow the same rule:

```x
class Point {
    x: i64
    y: i64
}

var a = Point(x: 1, y: 2)
var b = a
b.x = 99
print(a.x, b.x)
```

Output:

```text
99 99
```

If you want an independent copy, build a new object or collection. X does not
copy a list or a class implicitly on assignment.

### `val` is not deep immutability

`val` prevents rebinding the name. It does not freeze the object the name refers
to.

```x
val scores = { ana: 10 }
scores["bob"] = 20      // allowed: the map is mutated, not rebound
print(scores)

val xs = [1, 2]
xs.push(3)              // allowed: the list is mutated
print(xs)
```

For classes, the verifier adds a useful safety rule: direct field assignment
through an immutable binding is rejected.

```x
class Point {
    x: i64
    y: i64
}

val p = Point(x: 1, y: 2)
// p.x = 3              // error E0207: field of immutable binding
```

Declare `var p` when you intend to mutate the object's fields directly. But
remember that another reference to the same object can still mutate it:

```x
var p = Point(x: 1, y: 2)
val alias = p
p.x = 3
print(alias.x)          // 3
```

> **Gotcha.** “Immutable binding” means “this name will not point at a different
> value”. It does not mean “the value is deep-frozen”. Collections are mutable;
> class instances are mutable; strings are immutable. This distinction matters
> when two parts of a program share data.

Chapter 0.9 and chapter 0.10 explore aliasing with collections and classes.

## 0.3.10 A worked example: a shopping total

```x
var price = 12
var quantity = 3
var shipping = 5

var subtotal = price * quantity
var total = subtotal + shipping

print("subtotal:", subtotal)
print("shipping:", shipping)
print("total:", total)
```

Output:

```text
subtotal: 36
shipping: 5
total: 41
```

Trace the variables:

| Line | `price` | `quantity` | `shipping` | `subtotal` | `total` |
|---|---|---|---|---|---|
| after declarations | 12 | 3 | 5 | — | — |
| `subtotal = ...` | 12 | 3 | 5 | 36 | — |
| `total = ...` | 12 | 3 | 5 | 36 | 41 |

Now change `quantity` to `4`. You only edit one line; both the subtotal and total
update. That is the value of names: one source of truth.

## 0.3.11 Swapping two values

A classic exercise. Given two variables, exchange their values.

```x
var a = 1
var b = 2

val temp = a
a = b
b = temp

print(a, b)
```

Output:

```text
2 1
```

Why the temporary? Try without it:

```x
var a = 1
var b = 2

a = b      // a becomes 2; the old 1 is lost
b = a      // b becomes 2, not 1
print(a, b)
```

Output:

```text
2 2
```

The first assignment destroys the only copy of `a`'s old value. The temporary
holds it until it is needed. This is not a trick about X; it is a consequence of
assignment overwriting a box. Whenever you overwrite a value you still need,
save it first.

## 0.3.12 Accumulators and counters

Two patterns appear everywhere.

A **counter** counts events:

```x
var count = 0
count = count + 1
count = count + 1
count = count + 1
print("count:", count)
```

Output:

```text
count: 3
```

An **accumulator** combines values:

```x
var sum = 0
sum = sum + 10
sum = sum + 20
sum = sum + 30
print("sum:", sum)
```

Output:

```text
sum: 60
```

The pattern is always:

```text
initialise to the identity value (0 for sum, 1 for product, empty for a list)
for each item: combine the accumulator with the item
use the accumulator after the loop
```

The identity value matters. Starting a sum at `1` is wrong; starting a product at
`0` is wrong. Chapter 0.7 turns these into loops.

## 0.3.13 Constants instead of magic numbers

A **magic number** is a literal whose meaning is not explained.

```x
if speed > 88 {
    print("fast")
}
```

Why 88? A reader has to guess. A constant puts the meaning in one place:

```x
const SPEED_LIMIT: i64 = 88

if speed > SPEED_LIMIT {
    print("fast")
}
```

Now the comparison explains itself, and changing the limit changes every use.
Use constants for limits, sizes, protocol values, repeated strings, and anything
that would otherwise be copied into several places.

Do not turn every number into a constant. `var i = 0` does not need a constant.
The test is whether the number has a meaning that a name can state better.

## 0.3.14 Common errors, one by one

### Using a name before declaring it

```x
print(total)
var total = 0
```

`E0201: undefined name \`total\``. The declaration must appear before the use in
the same scope, and top-level statements run in order.

### Assigning to an undeclared name

```x
total = 10
```

`E0201: undefined name \`total\``. Declaration and first assignment are one
step: `var total = 10`.

### Reassigning a `val`

```x
val x = 1
x = 2
```

`E0207: cannot assign to immutable binding \`x\``. Either change the declaration
to `var`, or use a new name.

### Changing the type

```x
var x = 1
x = "one"
```

`E0203: type mismatch in assignment: expected \`i64\`, got \`string\``. A variable
keeps the type it was declared with.

### Wrong initialiser type

```x
val x: i64 = "one"
```

`E0203`. The annotation and the value disagree. Fix one of them.

### Missing initialiser

```x
var x
```

`E0102: expected \`=\``. Every declaration needs a value.

### `const` without a type

```x
const LIMIT = 10
```

`E0102: \`const\` requires an explicit type`. Write `const LIMIT: i64 = 10`.

### Duplicate declaration

```x
val x = 1
val x = 2
```

`E0209: duplicate declaration of \`x\``. Rename one, or remove the second.

### Out of scope

```x
{
    val x = 1
}
print(x)
```

`E0201: undefined name \`x\``. The name died with the block.

### Confusing `=` and `==`

```x
var x = 1
if x = 1 {
    print("one")
}
```

Invalid: assignment is not an expression. Use `x == 1` for comparison.

### Mixing strings and numbers

```x
print("total: " + 42)
```

`runtime error: cannot add values of different types`. `+` on a string
concatenates strings. Convert the number first:

```x
print("total: " + str(42))
```

Or let `print` separate the values:

```x
print("total:", 42)
```

### Expecting `val` to freeze a collection

```x
val xs = [1, 2]
xs.push(3)
print(xs)       // [1, 2, 3]
```

`val` freezes the name, not the list. If you need an independent copy, build a
new list.

## 0.3.15 Debugging with variables

When a value is not what you expect, print it with a label and the place where
you are:

```x
var total = 0
var i = 1

while i <= 3 {
    print("before: i =", i, "total =", total)
    total = total + i
    i = i + 1
    print("after:  i =", i, "total =", total)
}
```

The output is a trace. It is ugly, and that is fine. Remove the prints when the
bug is fixed.

A trace table is often better than print statements because it forces you to
state what you expect:

| Iteration | `i` before | `total` before | `total` after | `i` after |
|---|---|---|---|---|
| 1 | 1 | 0 | 1 | 2 |
| 2 | 2 | 1 | 3 | 3 |
| 3 | 3 | 3 | 6 | 4 |

If the actual output differs from the table, the first differing row tells you
where your model is wrong. Chapter 0.15 turns this into a full method.

## 0.3.16 Exercises

1. Declare a `val` for your age, a `var` for a score, and a `const` for the
   number of days in a week. Print all three.
2. Predict the output, then run it:
   ```x
   var x = 5
   var y = x
   y = 9
   print(x, y)
   ```
3. Predict the output, then run it:
   ```x
   val a = [1, 2]
   val b = a
   b.push(3)
   print(a, b)
   ```
4. Write a swap without looking at the chapter. Then explain why the temporary
   is necessary.
5. Write a program that computes the area and perimeter of a rectangle using
   named variables. Use `val` where possible.
6. Take the shopping total example and change the price to `9`, quantity to `5`,
   shipping to `0`. Trace the values by hand before running.
7. Create a block with an inner variable that shadows an outer one. Print both
   inside and outside. Explain the output.
8. Write a program with a duplicate declaration and read the error. Fix it by
   renaming one variable.
9. Write a program with a `val`, then try to reassign it. Read the error code.
10. Write a program that uses `const` without a type. Read the error, then fix it.
11. Explain the difference between `val` and `var` in one sentence. Then explain
    why `val xs = [1]` does not prevent `xs.push(2)`.
12. Use a counter and an accumulator to compute the sum and count of the numbers
    `4, 7, 10`. Print both.

## 0.3.17 What to remember

- A variable has a name, value, type, location, mutability and scope.
- `val` is immutable, `var` is mutable, `const` is immutable and needs a type.
- `=` assigns; `==` compares. Assignment is a statement, not an expression.
- The type is fixed at declaration; values are type-checked on assignment.
- Every declaration needs an initial value.
- Block scope: inner blocks see outer names, not the reverse.
- Shadowing creates a new variable; duplicate declarations in one scope are
  errors.
- Numbers, booleans and strings behave like values. Lists, maps and classes
  behave like references.
- `val` freezes the name, not the object. Strings are immutable; collections and
  class instances are mutable.
- Use names and constants to explain values instead of repeating magic numbers.
- When in doubt, print the value with a label and trace the state by hand.

Next: [numbers, arithmetic and bits](t03-numbers.md).
