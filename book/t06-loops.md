# 0.7 Loops: doing things again and again

A loop repeats a block of code. That sounds simple, and it is, but loops are
where programs become powerful and where beginners create infinite hangs,
off-by-one errors and wrong accumulators. This chapter teaches the three loop
forms in X, how to trace them, and how to design a loop so it terminates.

## 0.7.1 Why loops exist

Suppose you want to print the numbers 1 through 5:

```x
print(1)
print(2)
print(3)
print(4)
print(5)
```

That works. Now print 1 through 1000. Copying a line a thousand times is not a
program; it is a typo generator. A loop states the repetition once:

```x
var i = 1
while i <= 5 {
    print(i)
    i = i + 1
}
```

The loop has four parts:

1. **initialisation**: `var i = 1`;
2. **condition**: `i <= 5`;
3. **body**: `print(i)`;
4. **update**: `i = i + 1`.

If any of these is wrong, the loop misbehaves. If the update is missing, the
condition never changes and the loop never ends.

> **In plain words.** A loop is “keep doing this while the answer to a question
> is yes”. You must make sure something changes, or the answer stays yes forever.

## 0.7.2 `while`

The `while` loop checks its condition before every iteration.

```x
var i = 3

while i > 0 {
    print(i)
    i = i - 1
}

print("liftoff")
```

Output:

```text
3
2
1
liftoff
```

Trace it:

| Check | `i` | Action |
|---|---|---|
| `3 > 0` true | 3 | print 3, `i` becomes 2 |
| `2 > 0` true | 2 | print 2, `i` becomes 1 |
| `1 > 0` true | 1 | print 1, `i` becomes 0 |
| `0 > 0` false | 0 | exit loop |

If the condition is false at the start, the body never runs:

```x
var i = 0
while i > 0 {
    print("never")
}
print("done")
```

Output:

```text
done
```

### The update is your responsibility

This is an infinite loop:

```x
var i = 0
while i < 3 {
    print(i)
    // forgot i = i + 1
}
```

`i` stays `0`, the condition stays true, and the program prints `0` forever. If
you run it, you will need to stop the process (`Ctrl-C` in a terminal).

A correct loop changes something that the condition depends on:

```x
var i = 0
while i < 3 {
    print(i)
    i = i + 1
}
```

The update does not have to be `+ 1`. It can be any change that makes progress:

```x
var n = 100
while n > 1 {
    print(n)
    if n % 2 == 0 {
        n = n / 2
    } else {
        n = 3 * n + 1
    }
}
print(n)
```

This is the Collatz sequence. It is not known whether it terminates for every
starting value, which makes it a good reminder: a loop terminates only if its
condition eventually becomes false. “Probably” is not a proof.

## 0.7.3 `repeat ... until`

A `repeat` loop checks its condition **after** the body. The body always runs at
least once.

```x
var n = 0

repeat {
    n = n + 1
    print("n is", n)
} until n >= 3
```

Output:

```text
n is 1
n is 2
n is 3
```

The condition `n >= 3` is checked after each body execution. When it becomes
true, the loop exits. Notice the polarity: `while` continues **while** the
condition is true; `repeat ... until` continues **until** the condition is true.

Use `repeat` when the body must happen at least once:

- read or generate a value, then validate it;
- perform an action, then check whether it succeeded;
- advance a state machine, then check for a terminal state.

If the condition is already true before the loop, `repeat` still runs once:

```x
var n = 10
repeat {
    print("once")
} until n > 5
```

Output:

```text
once
```

`while n > 5` would have skipped the body.

## 0.7.4 `for` over a range

The most common counted loop in X is `for` over a range.

```x
for i in 0..5 {
    print(i)
}
```

Output:

```text
0
1
2
3
4
```

`0..5` is **exclusive** at the upper end: it includes 0, 1, 2, 3, 4, but not 5.
This is the half-open convention used by many languages because it composes
well: `0..n` has exactly `n` values, and adjacent ranges do not overlap.

For an inclusive upper bound, use `..=`:

```x
for i in 0..=5 {
    print(i)
}
```

Output:

```text
0
1
2
3
4
5
```

The loop variable is declared by the loop. You do not write `var i`. It takes the
integer type of the bounds.

### Bounds are evaluated once

The start and end expressions are evaluated once, before the loop begins. This
matters if they contain function calls or variables that change inside the body.
The loop counts from the initial start toward the initial end.

```x
var limit = 3
for i in 0..limit {
    print(i)
    limit = 10       // does not extend this loop
}
```

Output is `0 1 2`, not ten values. The end was fixed at 3.

### Ranges count upward

`for i in 0..5` counts upward by one. There is no step value in the range syntax.
To count downward, use `while`:

```x
var i = 5
while i > 0 {
    print(i)
    i = i - 1
}
```

To count by twos, use a `while` loop or compute the value from the loop index:

```x
for i in 0..5 {
    print(i * 2)
}
```

Output: `0 2 4 6 8`.

## 0.7.5 `for` over collections

`for` also walks a list:

```x
val names = ["Ada", "Grace", "Linus"]

for name in names {
    print("hello,", name)
}
```

Output:

```text
hello, Ada
hello, Grace
hello, Linus
```

And a map, with key and value:

```x
val ages = { ada: 36, grace: 85, linus: 54 }

for name, age in ages {
    print(name, "is", age)
}
```

Output follows insertion order:

```text
ada is 36
grace is 85
linus is 54
```

Chapter 0.9 covers lists and maps in detail. The important point here is that
`for` works on any iterable the language supports; you do not need an index
unless you need the position.

If you need both the index and the value, use a counter:

```x
val names = ["Ada", "Grace", "Linus"]
var i = 0

for name in names {
    print(i, name)
    i = i + 1
}
```

Output:

```text
0 Ada
1 Grace
2 Linus
```

## 0.7.6 `break` and `continue`

`break` exits the nearest enclosing loop immediately. `continue` skips the rest
of the current iteration and starts the next one.

```x
for i in 1..=10 {
    if i == 3 {
        continue
    }
    if i == 8 {
        break
    }
    print(i)
}
```

Output:

```text
1
2
4
5
6
7
```

- At `i == 3`, `continue` jumps to the next iteration, so 3 is not printed.
- At `i == 8`, `break` exits the loop, so 8, 9 and 10 are not printed.

`break` and `continue` only affect the innermost loop. In nested loops, a `break`
inside the inner loop does not exit the outer loop.

```x
for row in 0..3 {
    for col in 0..3 {
        if col == 1 {
            break
        }
        print(row, col)
    }
}
```

Output:

```text
0 0
1 0
2 0
```

The inner `break` ends the inner loop; the outer loop continues with the next
row. To exit both, use a flag or return from a function:

```x
var stop = false

for row in 0..3 {
    for col in 0..3 {
        if row == 1 && col == 1 {
            stop = true
            break
        }
        print(row, col)
    }
    if stop {
        break
    }
}
```

**Gotcha:** a `continue` in a `while` loop can skip the update and create an
infinite loop.

```x
var i = 0
while i < 5 {
    if i == 2 {
        continue     // i never becomes 3
    }
    i = i + 1
}
```

Put the update before the `continue`, or structure the condition so the update
always happens.

## 0.7.7 The accumulator and counter patterns

### Sum

```x
var sum = 0
for i in 1..=10 {
    sum = sum + i
}
print("sum:", sum)
```

Output:

```text
sum: 55
```

### Product

```x
var product = 1
for i in 1..=5 {
    product = product * i
}
print("5! =", product)
```

Output:

```text
5! = 120
```

The identity value matters: `0` for sum, `1` for product. Starting a product at
`0` makes every result `0`.

### Count

```x
var count = 0
val values = [4, 7, 10, 13, 16]

for v in values {
    if v % 2 == 0 {
        count = count + 1
    }
}
print("even values:", count)
```

Output:

```text
even values: 3
```

### Maximum

```x
val values = [4, 19, 7, 12]
var max = values[0]

for v in values {
    if v > max {
        max = v
    }
}
print("max:", max)
```

Output:

```text
max: 19
```

This assumes the list is non-empty. For an empty list, `values[0]` fails. Decide
what the maximum of nothing means before writing the loop.

### Search

```x
val names = ["Ada", "Grace", "Linus"]
var found = false

for name in names {
    if name == "Grace" {
        found = true
        break
    }
}
print("found:", found)
```

The `break` avoids doing unnecessary work after the answer is known. Without it,
the loop continues and simply leaves `found` true.

## 0.7.8 Off-by-one errors

An off-by-one error is a loop that runs once too many or once too few times.
The usual causes are `<` versus `<=`, starting at 0 versus 1, and using the
length as an index.

Correct: print indices 0 through `len - 1`.

```x
val xs = [10, 20, 30]

var i = 0
while i < xs.len() {
    print(xs[i])
    i = i + 1
}
```

Output:

```text
10
20
30
```

Wrong: `i <= xs.len()` tries index 3 on a three-element list, which is out of
bounds.

For ranges, remember:

- `0..n` has `n` values: 0 through `n - 1`.
- `0..=n` has `n + 1` values: 0 through `n`.

If you want “the first 10 numbers”, use `0..10`. If you want “numbers 1 through
10”, use `1..=10`.

### Fencepost reasoning

If you plant a fence with 10 sections, how many posts? It depends on whether both
ends have posts. Programming has the same issue:

- number of loop iterations for `0..n` is `n`;
- number of boundaries between `n` items is `n - 1`;
- number of inclusive values from `a` to `b` is `b - a + 1`.

Write the counts down before writing the loop.

## 0.7.9 Nested loops

A nested loop runs the inner loop completely for each iteration of the outer
loop.

```x
for row in 1..=3 {
    var line = ""
    for col in 1..=3 {
        line = line + str(row * col) + "\t"
    }
    print(line)
}
```

Output:

```text
1	2	3	
2	4	6	
3	6	9	
```

The inner loop builds one row; the outer loop prints each row. The total number
of body executions is the product of the counts: 3 × 3 = 9.

Nested loops are useful for grids, tables, pairwise comparisons and searching
combinations. They become expensive quickly: 100 × 100 is 10,000 iterations; 1000
× 1000 is a million. Know the cost before nesting deeply.

## 0.7.10 Worked examples

### Sum from 1 to n

```x
var n = 10
var sum = 0

for i in 1..=n {
    sum = sum + i
}

print("sum:", sum)
```

Output: `sum: 55`. For `n = 0`, the loop does not run and the sum stays 0. For a
negative `n`, `1..=-5` is an empty range on this implementation's ascending
counter, so the sum is 0; decide whether negative input should be an error.

### Factorial

```x
var n = 5
var result = 1
var i = 1

while i <= n {
    result = result * i
    i = i + 1
}

print(n, "! =", result)
```

Output: `5 ! = 120`.

### FizzBuzz

Print numbers 1 through 15, but replace multiples of 3 with `Fizz`, multiples of
5 with `Buzz`, and multiples of both with `FizzBuzz`.

```x
for i in 1..=15 {
    if i % 15 == 0 {
        print("FizzBuzz")
    } else if i % 3 == 0 {
        print("Fizz")
    } else if i % 5 == 0 {
        print("Buzz")
    } else {
        print(i)
    }
}
```

The order is essential. If you test `i % 3 == 0` first, 15 prints `Fizz` and the
`FizzBuzz` branch is unreachable.

### Primes up to a limit

```x
var limit = 30

for n in 2..=limit {
    var is_prime = true
    var d = 2

    while d * d <= n {
        if n % d == 0 {
            is_prime = false
            break
        }
        d = d + 1
    }

    if is_prime {
        print(n)
    }
}
```

Output:

```text
2
3
5
7
11
13
17
19
23
29
```

The inner loop only tests divisors up to the square root of `n`. Once `d * d > n`,
any remaining factor would have a partner smaller than `d`, which was already
tested.

### Reverse the digits of a positive number

```x
var n = 12345
var reversed = 0

while n > 0 {
    var digit = n % 10
    reversed = reversed * 10 + digit
    n = n / 10
}

print("reversed:", reversed)
```

Output: `reversed: 54321`.

Trace the first iteration: `12345 % 10` is 5; `reversed` becomes 5; `12345 / 10`
is 1234. The loop peels digits from the right and builds the result from the
left.

### A countdown with `repeat`

```x
var fuel = 3

repeat {
    print("fuel:", fuel)
    fuel = fuel - 1
} until fuel == 0

print("empty")
```

Output:

```text
fuel: 3
fuel: 2
fuel: 1
empty
```

The body runs before the check, so the initial state is printed even if it is
already terminal. Make sure that is what you want.

## 0.7.11 Infinite loops and how to escape them

An infinite loop is not always a bug. A server may loop forever by design:

```x
while true {
    // wait for work, handle it
    // break when shutdown is requested
}
```

But an accidental infinite loop usually has one of these causes:

- the update is missing;
- the update changes the wrong variable;
- the condition uses the wrong variable;
- the update moves away from the exit condition;
- `continue` skips the update;
- integer division or modulo prevents progress (`n = n / 10` when `n` is 0–9
  and the condition is `n > 0` works, but `n = n * 0` does not).

To debug one:

1. Add a print at the top of the loop with the loop variables.
2. Run for a few iterations and stop the process.
3. Compare the values with what the condition expects.
4. Find the first iteration where progress stops.

Do not add a random `break` to make it stop. Fix the progress condition.

> **Gotcha.** A loop that prints nothing and never ends looks like a frozen
> terminal. Before assuming the machine is broken, check whether your program is
> spinning in a loop with no output.

## 0.7.12 Common errors

### Forgetting the update

```x
var i = 0
while i < 3 {
    print(i)
}
```

Infinite. Add `i = i + 1`.

### Updating after `continue`

```x
while i < 3 {
    if i == 1 {
        continue
    }
    i = i + 1
}
```

When `i` reaches 1, the update is skipped forever. Move the update before the
conditional, or use a `for` loop.

### Off-by-one

```x
for i in 0..=xs.len() {
    print(xs[i])
}
```

The last index is `len - 1`. Use `0..xs.len()`.

### Modifying a collection while iterating

```x
val scores = { a: 1, b: 2, c: 3 }
for key, value in scores {
    if value == 2 {
        scores.delete(key)
    }
}
```

The iteration index and the collection length can get out of sync. Build a new
list, collect keys to delete after the loop, or iterate backwards with a `while`
when deleting. The safe pattern depends on the collection; do not assume the loop
adapts.

### Using the loop variable after the loop

The loop variable belongs to the loop. Do not rely on its value after the loop
ends. Keep a separate variable if you need the final value.

### Confusing `while` and `repeat ... until`

`while cond` runs **while** `cond` is true. `repeat ... until cond` runs **until**
`cond` becomes true. They have opposite stopping conditions.

### A condition that never changes

```x
var ready = false
while !ready {
    print("waiting")
}
```

Nothing sets `ready` to true. The loop waits forever. In a real program, another
thread, an interrupt or an input event might change it; in a single-threaded
program, nothing will.

## 0.7.13 Exercises

1. Print the numbers 1 through 10 with a `while` loop.
2. Print the numbers 10 down to 1 with a `while` loop.
3. Print the even numbers from 0 to 20 with a `for` range.
4. Sum the numbers from 1 to 100. Print the result.
5. Compute 6! with a loop.
6. Print a 5 × 5 multiplication table.
7. Print FizzBuzz for 1 through 30.
8. Find the largest value in `[4, 19, 7, 12, 19]` without using a builtin.
9. Count how many values in a list are negative.
10. Reverse the digits of 98765.
11. Print the primes below 50.
12. Write a loop that searches a list for `"Grace"` and stops when found.
13. Fix the infinite loop in section 0.7.2.
14. Explain the difference between `0..5` and `0..=5`.
15. Explain why `for i in 0..xs.len()` is correct and `0..=xs.len()` is not.

## 0.7.14 What to remember

- A loop needs initialisation, a condition, a body and progress toward exit.
- `while` checks before the body; `repeat ... until` checks after it.
- `for i in 0..n` is exclusive; `0..=n` is inclusive; bounds are evaluated once.
- `for` walks lists and maps directly.
- `break` exits the nearest loop; `continue` skips to the next iteration.
- `continue` can skip a needed update in a `while` loop.
- Accumulators start at an identity value: 0 for sum, 1 for product.
- Off-by-one errors come from `<` versus `<=` and from using length as an index.
- Nested loops multiply their iteration counts.
- If a loop never ends, print its state and find where progress stops.

Next: [functions](t07-functions.md).
