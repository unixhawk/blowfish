# 0.4 Numbers, arithmetic and bits

Numbers are the first data type most programs use, and the first place where
beginners meet surprising behaviour. X separates integers from floating-point
numbers, checks integer overflow, and gives you explicit casts. This chapter
explains what each choice means and how to avoid the classic traps.

## 0.4.1 Two families of numbers

X has two numeric families:

- **integers**: whole numbers, positive, negative or zero;
- **floating-point numbers**: numbers with a fractional part, stored in a form
  similar to scientific notation.

```x
val whole = 42          // integer, type i64 by default
val fraction = 3.5      // float, type f64 by default
```

They are different types. You cannot add an integer to a float without a cast.

```x
val a = 1
val b = 2.5
// print(a + b)        // error: cannot add values of different types
print(a as f64 + b)    // 3.5
```

This strictness is deliberate. X does not mix integer and float arithmetic
silently. That is a common source of wrong prices, wrong timings and wrong sensor
readings. X makes the conversion visible.

> **In plain words.** An integer counts things. A float measures things. Do not
> use a float to count money unless you have thought very carefully about
> rounding.

## 0.4.2 Writing integer literals

Integers can be written in four bases:

```x
print(42)          // decimal
print(0x2A)        // hexadecimal, 42
print(0b101010)    // binary, 42
print(0o52)        // octal, 42
```

Underscores make long literals readable and are ignored by the compiler:

```x
print(1_000_000)
print(0xFF_FF)
print(0b1111_0000)
```

All of these print in decimal, because `print` formats integers as decimal. The
base is a convenience for the programmer, not a property of the value.

There are also type suffixes, but explicit annotations are usually clearer:

```x
val a = 10u8        // u8 literal
val b: u8 = 10      // the same value, clearer intent
```

Use the annotation form in this book.

## 0.4.3 Fixed widths and ranges

X integers have a fixed width. The width determines how large a value can be and
how many bytes it occupies.

| Type | Bytes | Minimum | Maximum |
|---|---|---|---|
| `i8` | 1 | -128 | 127 |
| `i16` | 2 | -32,768 | 32,767 |
| `i32` | 4 | -2,147,483,648 | 2,147,483,647 |
| `i64` | 8 | about -9.22 × 10^18 | about 9.22 × 10^18 |
| `u8` | 1 | 0 | 255 |
| `u16` | 2 | 0 | 65,535 |
| `u32` | 4 | 0 | 4,294,967,295 |
| `u64` | 8 | 0 | see the note below |
| `usize` | 8 on the host | 0 | see the note below |

The `i` types are signed: they can hold negative values. The `u` types are
unsigned: they hold only zero and positive values. `usize` is an unsigned type
sized for addressing memory; on the 64-bit host it behaves like `u64`.

This implementation stores every integer in a signed 64-bit VM slot. As a
result, `u64` and `usize` values are currently range-checked to the signed 64-bit
maximum (`9223372036854775807`), not the full mathematical unsigned range. For
ordinary beginner programs this distinction never matters; for protocol work it
does. The Appendix A table is the compact reference.

The default `i64` is a good general-purpose choice. Use narrower types when the
width is part of the problem:

- `u8` for bytes and protocol fields;
- `u16` for ports and small identifiers;
- `u32` for register values and hardware addresses;
- `i32` when interfacing with a C API that uses `int32_t`;
- `usize` for sizes and indices in systems code.

Narrow types are not just documentation. X checks that a value fits:

```x
var small: u8 = 255
print(small)

small = 256          // runtime error: integer out of range for u8: 256
```

The error is catchable with `try`/`catch`; chapter 0.12 shows how.

> **Gotcha.** A type annotation is not a request to truncate. X does not silently
> wrap `256` to `0`. It reports an error. Wrapping is available only through an
> explicit operation that says so, not through ordinary assignment.

## 0.4.4 Checked arithmetic

Integer arithmetic is checked. If a result cannot fit in the integer type, X
raises a runtime error instead of producing a wrong number.

```x
func add8(a: u8, b: u8): u8 {
    return a + b
}

try {
    print(add8(200, 100))
} catch e {
    print("caught:", e)
}
```

The return value of `add8` is range-checked against `u8`, so the result `300`
raises an error instead of becoming `44`. The important guarantee is: a `u8`
never silently holds `300`.

For `i64`, the check is against the limits of a 64-bit signed integer:

```x
var big = 9223372036854775807
// print(big + 1)      // runtime error: integer overflow in addition
```

Do not rely on overflow wrapping. This particular overflow is a VM fault: it stops
the program rather than becoming a catchable exception. Fixed-width range checks
at assignment, return and cast are the catchable kind; chapter 0.12 explains the
difference. If you need modular arithmetic, use bitwise operations or an explicit
wider type, and document the intent.

## 0.4.5 Division and remainder

Integer division truncates toward zero. It does not round to the nearest number.

```x
print(7 / 2)       // 3
print(-7 / 2)      // -3
print(7 / -2)      // -3
print(-7 / -2)     // 3
```

The remainder operator `%` follows the sign of the dividend:

```x
print(7 % 3)       // 1
print(-7 % 3)      // -1
print(7 % -3)      // 1
print(-7 % -3)     // -1
```

This matters for “is it even?” tests:

```x
func is_even(n: i64): bool = n % 2 == 0
```

It works for negative numbers because `-4 % 2` is `0`, and `-3 % 2` is `-1`,
which is not zero.

Division by zero is an error:

```x
var d = 0
// print(10 / d)    // runtime error: division by zero
```

Always check a divisor that comes from input or from another computation:

```x
var total = 10
var count = 0

if count != 0 {
    print("average:", total / count)
} else {
    print("no values")
}
```

`%` with zero is also an error. `%` requires two integers; it is not defined for
floats in X.

> **Gotcha.** `5 / 2` is `2`, not `2.5`. If you want a fractional result, make
> at least one operand a float: `5 as f64 / 2.0`.

## 0.4.6 Precedence and grouping

Arithmetic follows the usual precedence:

1. parentheses;
2. unary `-`;
3. `*`, `/`, `%`;
4. `+`, `-`;
5. comparisons;
6. equality;
7. `&&`;
8. `||`.

```x
print(2 + 3 * 4)       // 14, not 20
print((2 + 3) * 4)     // 20
print(10 - 2 - 3)      // 5, left to right
print(2 * 3 % 4)       // 2, left to right
```

When a formula is even slightly complicated, add parentheses. They cost nothing
at run time and remove a class of bugs:

```x
val fahrenheit = (celsius * 9.0 / 5.0) + 32.0
```

Mixed integer/float expressions fail at run time, so parentheses do not let you
skip a cast:

```x
val c = 20
// val f = c * 9.0 / 5.0 + 32.0    // runtime error: int and float mixed
val f = (c as f64) * 9.0 / 5.0 + 32.0
```

## 0.4.7 Floating-point numbers

Floats represent numbers with a fractional part using a fixed number of bits.
X has `f32` (4 bytes, about 7 decimal digits of precision) and `f64` (8 bytes,
about 15 decimal digits). The default is `f64`.

```x
val pi = 3.14159
val tiny = 0.000001
val big = 1.0e9

print(pi)
print(tiny)
print(big)
```

`print` uses a compact format (`%g` in C terms), so very large or very small
numbers may appear in scientific notation. The value is still a float; only the
display changes.

### Floats are approximations

Most decimal fractions cannot be represented exactly in binary. This is not an X
bug; it is how IEEE-754 floating point works.

```x
print(0.1 + 0.2 == 0.3)      // false
print(0.1 + 0.2)             // prints a rounded 0.3
```

The printed value looks like `0.3` because the formatter rounds, but the stored
value is slightly different. Never compare floats with `==` unless you know the
values are exact (for example, integers converted to floats).

Use a tolerance:

```x
func close_enough(a: f64, b: f64): bool {
    var diff = a - b
    if diff < 0.0 {
        diff = -diff
    }
    return diff < 0.000001
}

print(close_enough(0.1 + 0.2, 0.3))
```

The function takes the absolute difference and compares it to a small epsilon.
Chapter 0.8 explains functions; for now, read it as “are these close enough?”.

> **Gotcha.** Money is not a float. Store cents as integers, or use a dedicated
> decimal type from a library. `0.1 + 0.2` problems become accounting errors at
> scale.

### Float division by zero

Integer division by zero is an error. Float division by zero produces infinity
or NaN according to IEEE-754:

```x
print(1.0 / 0.0)       // inf
print(0.0 / 0.0)       // nan
```

Casting `inf` or `nan` to an integer is an error, because there is no integer
value that represents it.

## 0.4.8 Casts

`as` converts a value. Numeric casts are checked.

```x
print(3.9 as i64)      // 3, truncates toward zero
print(-3.9 as i64)     // -3
print(7 as f64)        // 7.0
print(300 as u8)       // runtime error: out of range
```

Integer-to-integer casts check the destination range. Float-to-integer casts
truncate toward zero and reject `nan`, `inf` and out-of-range values. Integer-to-
float casts are direct. A same-type cast is allowed and does nothing.

Casting is not parsing. `"42" as i64` is not a string-to-integer conversion; the
verifier rejects it. X does not currently have a general string-to-number
builtin, so numeric input must be validated by other means.

> **Gotcha.** Casting does not round. `3.9 as i64` is `3`, not `4`. If you need
> rounding, add `0.5` for positive values before casting, and handle negatives
> separately.

## 0.4.9 Bitwise operations

Integers are stored as bits. X exposes the bitwise operators:

| Operator | Meaning | Example |
|---|---|---|
| `&` | bitwise AND | `5 & 3` → `1` |
| `\|` | bitwise OR | `5 \| 2` → `7` |
| `^` | bitwise XOR | `5 ^ 1` → `4` |
| `~` | bitwise NOT | `~0` → `-1` |
| `<<` | shift left | `1 << 4` → `16` |
| `>>` | shift right | `255 >> 4` → `15` |

Bitwise operations are most useful with flags. Each bit represents a yes/no
property:

```x
const READ: i64 = 1 << 0      // 1
const WRITE: i64 = 1 << 1     // 2
const EXEC: i64 = 1 << 2      // 4

var permissions = READ | WRITE

print("read:", (permissions & READ) != 0)
print("write:", (permissions & WRITE) != 0)
print("exec:", (permissions & EXEC) != 0)

permissions = permissions | EXEC
print("exec now:", (permissions & EXEC) != 0)
```

Output:

```text
read: true
write: true
exec: false
exec now: true
```

To clear a bit, use AND with the complement:

```x
permissions = permissions & ~WRITE
```

To toggle a bit, use XOR:

```x
permissions = permissions ^ READ
```

Compound assignments work too: `x &= mask`, `x |= flag`, `x ^= bit`, `x <<= 1`,
`x >>= 1`.

### Shifts and widths

A left shift by `n` multiplies by `2^n`; a right shift divides by `2^n` for
non-negative values. X checks the shift count, so shifting by a negative number
or by more bits than the type has is an error rather than undefined behaviour.

> **Gotcha.** `^` is XOR, not exponentiation. `5 ^ 2` is `7`, not `25`. X has no
> `**` operator. To compute a power, write a loop or a function.

## 0.4.10 Small numeric programs

### Average of two integers

```x
var a = 7
var b = 10
var average = (a + b) / 2
print("average:", average)      // 8, integer division
```

If you want a fractional average:

```x
var average = (a + b) as f64 / 2.0
print("average:", average)      // 8.5
```

### Minimum and maximum

```x
var a = 7
var b = 10

var smaller = a
if b < smaller {
    smaller = b
}

var larger = a
if b > larger {
    larger = b
}

print("smaller:", smaller, "larger:", larger)
```

### Seconds to hours, minutes, seconds

```x
var total_seconds = 3725

var hours = total_seconds / 3600
var remainder = total_seconds % 3600
var minutes = remainder / 60
var seconds = remainder % 60

print(hours, "h", minutes, "m", seconds, "s")
```

Output:

```text
1 h 2 m 5 s
```

This is a good example of `%` and `/` working together. `remainder` is what is
left after removing whole hours; `minutes` is how many whole minutes fit in that
remainder; `seconds` is what is left after removing whole minutes.

### Celsius to Fahrenheit

```x
var celsius = 21.5
var fahrenheit = (celsius * 9.0 / 5.0) + 32.0
print(celsius, "C =", fahrenheit, "F")
```

Output:

```text
21.5 C = 70.7 F
```

Notice the cast-free code: `celsius` is already an `f64`, so the whole expression
stays in floating point.

### A percentage

```x
var score = 37
var maximum = 50
var percent = (score as f64 / maximum as f64) * 100.0
print("score:", percent, "%")
```

Integer division would give `0` here, because `37 / 50` is `0`. Casting first is
essential.

## 0.4.11 Common errors

### Mixing integers and floats

```x
val x = 1 + 2.5
```

`runtime error: cannot add values of different types`. Cast one side.

### Assuming integer division gives a fraction

```x
print(1 / 2)       // 0
```

Use `1 as f64 / 2.0` for `0.5`.

### Using `%` with floats

```x
print(5.5 % 2.0)
```

`%` requires two integers. Use a float-aware formula or a library function.

### Overflow

```x
var x: u8 = 255
x = x + 1          // runtime error
```

Check the range before adding, or use a wider type.

### Casting out of range

```x
print(300 as u8)   // runtime error
```

A cast checks the destination. It does not wrap.

### Confusing `&` with `&&`

`&` is bitwise AND on integers. `&&` is logical AND on booleans. They are not
interchangeable.

### Using `^` for powers

`^` is XOR. There is no exponent operator. Write a loop or a function.

### Comparing floats exactly

```x
if 0.1 + 0.2 == 0.3 {
    print("equal")
} else {
    print("not equal")
}
```

Prints `not equal`. Use a tolerance.

## 0.4.12 Exercises

1. Print `255` in decimal, hex and binary literals. Confirm they are the same
   value.
2. Compute `7 / 2`, `7 % 2`, `-7 / 2`, `-7 % 2`. Predict before running.
3. Write a program that converts 3725 seconds to hours, minutes and seconds.
4. Compute the average of `7` and `10` as an integer, then as a float.
5. Write a program that checks whether `n` is even, for `n = -3, 0, 4`.
6. Use bit flags to represent read, write and execute permissions. Start with
   read and write, add execute, remove write, then print each check.
7. Convert `21.5` Celsius to Fahrenheit.
8. Compute `37/50` as a percentage, first incorrectly with integer division and
   then correctly with casts.
9. Try `300 as u8` inside `try`/`catch` and print the caught message.
10. Explain why `0.1 + 0.2 == 0.3` is false, in your own words.
11. Write a program that computes the minimum and maximum of three integers
    using `if` statements.
12. Find the bug: `val average = a + b / 2`. Fix it and explain the precedence.

## 0.4.13 What to remember

- Integers and floats are different types; convert explicitly with `as`.
- Integer literals support decimal, hex, binary and octal, plus `_` separators.
- Fixed-width integers are range-checked; overflow is an error, not a wrap.
- Integer division truncates toward zero; `%` follows the dividend's sign.
- Division or modulo by zero is an error.
- Floats are approximations; never compare them exactly unless you know they are
  exact.
- Casting to an integer truncates and checks the range; `inf` and `nan` are
  rejected.
- Bitwise operators work on integer bits; `^` is XOR, not power.
- Parenthesise formulas and cast before dividing when you need a fraction.

Next: [text and strings](t04-strings.md).
