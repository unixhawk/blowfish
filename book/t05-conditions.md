# 0.6 Conditions: teaching a program to choose

A program that can only run straight ahead is a calculator. Conditions let it
choose. X's conditions are strict: a condition must be a real `bool`, not a
number, string or object that is “sort of true”. This chapter explains the
boolean type, comparisons, `if`/`else`, logical operators, short-circuiting, and
the boundary mistakes that cause most condition bugs.

## 0.6.1 The boolean type

A `bool` has exactly two values: `true` and `false`.

```x
val ready = true
val finished = false
print(ready, finished)
```

Output:

```text
true false
```

Booleans are produced by comparisons and logical operators. They are consumed by
`if`, `while`, `&&`, `||` and `!`.

```x
val age = 20
val adult = age >= 18
print(adult)
```

Output:

```text
true
```

`adult` is not a number. It is a value of type `bool`. You cannot add it to a
number, and you cannot use a number where a condition is expected.

## 0.6.2 Comparisons

| Operator | Meaning | Example | Result |
|---|---|---|---|
| `==` | equal to | `3 == 3` | `true` |
| `!=` | not equal to | `3 != 4` | `true` |
| `<` | less than | `3 < 4` | `true` |
| `<=` | less than or equal | `4 <= 4` | `true` |
| `>` | greater than | `5 > 4` | `true` |
| `>=` | greater than or equal | `5 >= 6` | `false` |

Comparisons work on numbers and, for equality only, on strings and booleans.

```x
print(10 > 3)
print(10 == 3)
print("ada" == "ada")
print("ada" != "Ada")
print(true == false)
```

Output:

```text
true
false
true
true
false
```

X does not convert between unrelated types for comparison. Equality compares the
values as they are; an integer and a string are simply not equal.

```x
print(1 == "1")        // false, no conversion
```

Ordering (`<`, `<=`, `>`, `>=`) requires two numbers of the same kind. Comparing
a boolean with an integer, or a string with a number, is a runtime error, not a
silent conversion. A language that quietly converts `"1"` to `1` makes it easy to
accept invalid input; X makes the distinction visible.

> **Gotcha.** A single `=` is assignment. A double `==` is comparison. The
> compiler will not let you use `=` as a condition, but the habit of typing the
> wrong one is common. Read every condition twice.

### No chained comparisons

Mathematics lets you write `0 < x < 10`. X does not. The expression is parsed
left to right:

```x
// if 0 < x < 10 { ... }
```

`0 < x` produces a `bool`; then `< 10` tries to order a `bool` and an integer.
That fails at run time.

Write the two comparisons explicitly and join them:

```x
if x > 0 && x < 10 {
    print("x is between 0 and 10, exclusive")
}
```

## 0.6.3 `if` and `else`

The basic form:

```x
var temperature = 30

if temperature > 25 {
    print("hot")
}
```

If the condition is `true`, the block runs. If it is `false`, the block is
skipped. Execution continues after the block either way.

Add an alternative:

```x
if temperature > 25 {
    print("hot")
} else {
    print("not hot")
}
```

Exactly one of the two blocks runs. They are mutually exclusive.

Braces are required. This is not valid:

```x
// if temperature > 25
//     print("hot")
```

X uses braces to delimit blocks, so a block is always `{ ... }`. This avoids the
“dangling statement” bugs that languages with optional braces suffer from.

You may put parentheses around the condition for readability, but they are not
required:

```x
if (temperature > 25) {
    print("hot")
}
```

The book omits them unless grouping helps.

## 0.6.4 `else if` chains

When there are more than two cases, use `else if`:

```x
var score = 87

if score >= 90 {
    print("A")
} else if score >= 80 {
    print("B")
} else if score >= 70 {
    print("C")
} else {
    print("F")
}
```

Output:

```text
B
```

The tests run from top to bottom. The first true branch wins; the rest are
skipped.

**Order matters.** If you check `score >= 70` first, every score of 70 or more
gets a `C`, including 95:

```x
if score >= 70 {
    print("C")       // catches too much
} else if score >= 80 {
    print("B")
}
```

A good rule: order the branches from most specific or most restrictive to least
restrictive. For numeric ranges, go from high to low or low to high consistently.

There is no `elif` keyword. Write `else if`.

## 0.6.5 Nesting

An `if` can contain another `if`:

```x
var age = 16
var has_ticket = true

if age >= 18 {
    print("adult")
} else {
    if has_ticket {
        print("minor with ticket")
    } else {
        print("minor without ticket")
    }
}
```

Nesting expresses a decision that depends on a previous decision. Too much
nesting becomes hard to read. You can often flatten it by handling the easy
cases first:

```x
if age < 0 {
    print("invalid age")
} else if age < 18 && !has_ticket {
    print("minor without ticket")
} else if age < 18 {
    print("minor with ticket")
} else {
    print("adult")
}
```

This “guard” style exits or handles exceptional cases early, leaving the main
path unindented. Chapter 0.8 uses it in functions with `return`.

## 0.6.6 There is no truthiness

In some languages, `0`, `""`, `nil` and an empty list are “falsy”. In X they are
not conditions at all. A condition must be `bool`.

```x
// if 1 { ... }             // error: if condition must be bool, got i64
// if "hello" { ... }       // error: got string
// if nil { ... }           // error: got nil
```

Write the comparison you mean:

```x
var count = 0
if count != 0 {
    print("non-empty")
}

var name = ""
if name != "" {
    print("named")
}

var items = [1, 2]
if items.len() > 0 {
    print("has items")
}
```

`&&` and `||` also require `bool` operands. `1 && 2` is an error, not “both are
non-zero”.

> **In plain words.** X asks “is this true?”, not “is this thing vaguely
> convincing?”. You must state the question with a comparison.

## 0.6.7 Logical operators

| Operator | Meaning | True when |
|---|---|---|
| `&&` | AND | both sides are true |
| `\|\|` | OR | at least one side is true |
| `!` | NOT | the operand is false |

### Truth tables

AND:

| `a` | `b` | `a && b` |
|---|---|---|
| false | false | false |
| false | true | false |
| true | false | false |
| true | true | true |

OR:

| `a` | `b` | `a \|\| b` |
|---|---|---|
| false | false | false |
| false | true | true |
| true | false | true |
| true | true | true |

NOT:

| `a` | `!a` |
|---|---|
| false | true |
| true | false |

Examples:

```x
var age = 20
var member = true

if age >= 18 && member {
    print("adult member")
}

if age < 13 || age > 65 {
    print("reduced ticket")
}

if !member {
    print("guest")
}
```

### Short-circuit evaluation

`&&` and `||` do not always evaluate both sides.

- For `a && b`, if `a` is false, the result is false and `b` is not evaluated.
- For `a || b`, if `a` is true, the result is true and `b` is not evaluated.

This is not an optimisation detail; it is part of the language's meaning. It lets
you guard an unsafe operation with a safe check:

```x
val parts = "READ:sensor".split(":")

if parts.len() == 2 && parts[1] == "sensor" {
    print("target is sensor")
}
```

If `parts.len() == 2` is false, `parts[1]` is never evaluated, so no
index-out-of-bounds error occurs.

The same works with `||`:

```x
val name = ""

if name == "" || name == "guest" {
    print("anonymous")
}
```

If `name == ""` is true, the second comparison is skipped.

> **Gotcha.** Do not put a needed side effect on the right side of `&&` or `||`
> unless you are certain it should be skipped. Short-circuiting is predictable,
> but it can surprise you if you expect both sides to run.

### Precedence and parentheses

`!` binds tighter than comparison, which binds tighter than `&&`, which binds
tighter than `||`.

```x
if !ready && count > 0 {
    print("not ready, but has work")
}
```

This means `(!ready) && (count > 0)`.

When mixing `&&` and `||`, use parentheses to state your intent:

```x
if (age < 13 || age > 65) && member {
    print("discount")
}
```

Without parentheses, `&&` binds tighter, so the meaning changes. Do not make the
reader reconstruct the precedence table.

### De Morgan's laws

Two useful transformations:

- `!(a && b)` is the same as `!a || !b`.
- `!(a || b)` is the same as `!a && !b`.

Example:

```x
if !(age >= 18 && member) {
    print("not an adult member")
}
```

is equivalent to:

```x
if age < 18 || !member {
    print("not an adult member")
}
```

Use whichever is clearer for the problem.

## 0.6.8 Boundaries and off-by-one errors

Most condition bugs happen at boundaries. Decide whether each boundary is
included.

```x
// 0 through 9 inclusive
if x >= 0 && x < 10 {
    print("digit")
}

// 1 through 10 inclusive
if x >= 1 && x <= 10 {
    print("one to ten")
}
```

The difference between `<` and `<=` is one value. Write tests for that value:

- the smallest allowed value;
- the largest allowed value;
- one below the smallest;
- one above the largest;
- zero, if zero is special;
- a negative value, if negatives are possible.

For a range `0..10` in a loop, the upper bound is exclusive; for `0..=10` it is
inclusive. Conditions use comparisons, not ranges, but the same discipline
applies.

## 0.6.9 Worked examples

### Sign of a number

```x
var n = -7

if n > 0 {
    print("positive")
} else if n < 0 {
    print("negative")
} else {
    print("zero")
}
```

Only one branch runs. The final `else` catches zero and nothing else, because the
previous conditions cover positive and negative.

### Leap year

A year is a leap year if it is divisible by 4, except centuries, unless divisible
by 400.

```x
var year = 2024

if (year % 4 == 0 && year % 100 != 0) || year % 400 == 0 {
    print("leap year")
} else {
    print("common year")
}
```

Test boundary cases: 1900 (not leap), 2000 (leap), 2023 (not), 2024 (leap).

### Maximum of three numbers

```x
var a = 12
var b = 7
var c = 19

var max = a
if b > max {
    max = b
}
if c > max {
    max = c
}

print("max:", max)
```

This avoids a giant boolean expression. Start with one candidate, then let each
remaining value replace it if it is larger.

### A ticket price

```x
var age = 15
var price = 20

if age < 6 {
    price = 0
} else if age < 18 {
    price = price / 2
} else if age >= 65 {
    price = price / 2
}

print("price:", price)
```

The order matters. A 5-year-old matches the first branch and stops; a 70-year-old
fails the first two and matches the third.

### A simple login check

```x
val expected_user = "ada"
val expected_pass = "secret"

var user = "ada"
var pass = "secret"

if user == expected_user && pass == expected_pass {
    print("welcome")
} else {
    print("access denied")
}
```

This is a toy. It compares strings in memory; a real login system must hash
passwords, protect secrets, limit attempts and use a secure channel. The point
here is the boolean structure, not security.

## 0.6.10 Common errors

### Using `=` instead of `==`

```x
if x = 1 { ... }
```

Assignment is a statement, not an expression. This is a syntax error. Use `==`.

### Using bitwise `&` instead of logical `&&`

```x
if age > 18 & member { ... }
```

`&` expects integers and performs bitwise AND. Use `&&` for booleans.

### Using `||` with non-booleans

```x
if count || name { ... }
```

Both operands must be `bool`. Write `count != 0 || name != ""`.

### Chained comparison

```x
if 0 < x < 10 { ... }
```

Invalid. Join two comparisons with `&&`.

### Forgetting that `else if` is ordered

A broad condition first hides the more specific ones. Order from restrictive to
general.

### Boundary mistake

```x
if x > 0 && x < 10 {
    print("digit")
}
```

This excludes `0` and includes only 1–9. If you meant 0–9, use `x >= 0`.

### Missing braces

```x
if ready
    print("go")
```

Syntax error. X requires `{ ... }`.

### Comparing strings with `<`

```x
if "apple" < "banana" { ... }
```

String ordering is not part of the supported comparison set. Equality and
inequality work; ordering does not.

### Floating-point equality

```x
if 0.1 + 0.2 == 0.3 { ... }
```

False. Use a tolerance, as in chapter 0.4.

## 0.6.11 Exercises

1. Write a program that prints `positive`, `negative` or `zero` for a variable
   `n`. Test `-1`, `0` and `1`.
2. Write a grade program with boundaries 90, 80, 70 and below. Test 90, 89, 80,
   79, 70, 69.
3. Write the leap-year condition. Test 1900, 2000, 2023 and 2024.
4. Find the maximum of three numbers without using `&&` or `||`.
5. Write a condition that is true for ages 13–19 inclusive. Then write its
   negation using De Morgan's law.
6. Explain why `parts.len() == 2 && parts[1] == "x"` is safe when `parts` has one
   element.
7. Write a program that prints `true` for a valid percentage from 0 to 100
   inclusive, and `false` otherwise.
8. Write a ticket price program with at least three age bands.
9. Fix this condition: `if 0 < x < 100`.
10. Fix this condition: `if ready = true`.
11. Explain the difference between `&` and `&&`.
12. Write a condition that checks a string is non-empty and starts with `"GET "`.

## 0.6.12 What to remember

- A condition must be a real `bool`; X has no truthiness.
- `==` compares, `=` assigns. Assignment is not an expression.
- `if`/`else if`/`else` choose exactly one branch; order matters.
- Braces are required around every block.
- `&&` and `||` short-circuit; use that to guard unsafe operations.
- `!` negates a boolean; use parentheses when mixing operators.
- Decide boundaries explicitly and test them.
- There is no chained comparison; write `x > 0 && x < 10`.
- String equality is case-sensitive; ordering is not supported.
- Floats should be compared with a tolerance, not `==`.

Next: [loops](t06-loops.md).
