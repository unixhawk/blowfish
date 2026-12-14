# 0.15 Debugging and thinking like a programmer

Debugging is not a separate skill you learn after programming. It is the other
half of programming. You form a model of what the code should do, run it, compare
the result with the model, and fix the difference. This chapter gives you a
repeatable method and a catalogue of the mistakes beginners make most often.

## 0.15.1 The compiler is a collaborator

An error message is not an insult. It is a report from a program that checked
your code against the language's rules and found a disagreement. The disagreement
may be in your code, or in your understanding of the language. Both are useful to
know.

The worst response is to change random lines until the red text disappears. That
can make the error go away while leaving the bug in place. Read the message,
locate the code, form a hypothesis, and test it.

> **In plain words.** The compiler is a very literal proofreader. It does not
> know what you meant, but it knows the grammar and the types. When it complains,
> find out which rule you broke.

## 0.15.2 Reading a diagnostic

A typical diagnostic looks like this:

```text
scratch/demo.x:7:13: error[E0203]: type mismatch in assignment:
expected `i64`, got `string`
```

Read it in five pieces:

1. **file**: `scratch/demo.x`;
2. **line and column**: `7:13`;
3. **severity**: `error`;
4. **code**: `E0203`;
5. **message**: the rule that was broken.

The line and column usually point at the **use** that failed, not necessarily at
the **cause**. A variable declared with the wrong type may be reported at the
assignment three lines later. Follow the data backwards.

### Fix the first error first

Compilers often report a cascade. A missing `}` can make the parser misinterpret
everything after it. Fix the first error, re-run, and see what remains. Do not
try to fix ten messages at once.

### Know the common codes

| Code | Usually means | First thing to check |
|---|---|---|
| `E0102` | expected a token or construct | missing `)`, `]`, `=`, or keyword |
| `E0110` | unclosed block or string | a missing `}` or quote |
| `E0201` | undefined name | spelling, scope, declaration order |
| `E0202` | undefined function | spelling, declaration, arity |
| `E0203` | type mismatch | the two types in the message |
| `E0204` | wrong number of arguments | parameter list vs call |
| `E0206` | non-exhaustive match | missing enum variant or `_` |
| `E0207` | immutable binding | `val` vs `var`, field write through `val` |
| `E0208` | unknown field | class field name |
| `E0209` | duplicate declaration | same name in one scope |
| `E0218` | unknown method | method name or receiver type |
| `E0304` | integer range/overflow | destination type and value |
| `E0400` | unsupported lowering/AOT | feature not in the native subset |

Runtime errors do not always carry these codes. An index out of bounds or a
division by zero is reported by the VM when the value actually occurs. That is
why a program can check cleanly and still fail on a particular input.

### Use `blow check` to separate phases

```sh
./blow check scratch/demo.x
```

If `check` passes but `run` fails, the problem is a runtime value or state, not
syntax or types. If `check` fails, do not debug the runtime yet; there is nothing
to run.

For deeper inspection, `blow lex` prints tokens and `blow parse` prints the syntax
tree. They are useful when a line looks right but the parser disagrees.

## 0.15.3 Reduce to a minimal example

When a program misbehaves, copy it and delete everything unrelated. Keep
deleting until the bug disappears or the program is as small as possible. The
last version that still fails is the minimal reproduction.

A minimal example:

- is short enough to read in one screen;
- has no input, files or network unless the bug requires them;
- prints the wrong value deterministically;
- can be pasted into a bug report.

Reduction often reveals the bug by itself. A large program hides the interaction;
a small one shows it.

Do not reduce by deleting code from your only copy. Work on a copy, or use
version control. The goal is to preserve the failing behaviour, not to clean up
the project.

## 0.15.4 Print debugging

The oldest tool still works. Print the values that matter, with labels and
locations.

Bad:

```x
print(x)
```

Good:

```x
print("before loop: i =", i, "sum =", sum)
```

Better:

```x
print("average: before loop, len =", scores.len())
```

A label tells you which print produced the line when the output is long. Include
the loop variable, the accumulator and anything the condition depends on.

```x
var sum = 0
for i in 0..scores.len() {
    print("i =", i, "value =", scores[i], "sum before =", sum)
    sum = sum + scores[i]
    print("sum after =", sum)
}
```

Remove the prints when the bug is fixed. Do not leave noisy debugging output in a
finished program; use a proper log or a test instead.

### Trace tables

Printing is a trace in time. A table is a trace on paper.

| Iteration | `i` | `scores[i]` | `sum` before | `sum` after |
|---|---|---|---|---|
| 0 | 0 | 10 | 0 | 10 |
| 1 | 1 | 20 | 10 | 30 |
| 2 | 2 | 30 | 30 | 60 |

Writing the expected table before running forces you to state your model. The
first row that differs from reality is where the bug lives.

## 0.15.5 Test the boundaries

Most bugs live at the edges:

- zero;
- one;
- negative values;
- the smallest and largest allowed values;
- empty strings and empty lists;
- a missing map key;
- a list with one element;
- duplicate values;
- exactly the boundary of a condition (`<` versus `<=`);
- invalid input.

For `average(scores)`, test:

- `[10, 20, 30]` — normal;
- `[]` — empty;
- `[5]` — one element;
- `[0, 0, 0]` — all zero;
- a list containing a negative number.

For a loop that iterates a list, test length 0, 1 and 2. Many off-by-one errors
only appear at length 1 or at the last element.

## 0.15.6 Explain it out loud

Explain the code, line by line, to an imaginary person (or a rubber duck). Say
what each variable contains and why the next line is correct. The act of
verbalising often exposes the assumption you did not notice.

A useful prompt: “This loop should stop when ___. It stops when ___. The
difference is ___.”

## 0.15.7 Bisect changes

If the program worked before a change, find the smallest change that broke it.
If you have version control, compare the working and failing versions. If not,
keep copies and test halfway between them.

Bisection is not only for code. It works for data, configuration and input:

- halve the input list and see if it still fails;
- disable half the features;
- comment out half the new code;
- run with a smaller limit.

Each test should cut the search space in half. Random guessing does not.

## 0.15.8 A debugging session

Here is a buggy average function:

```x
func average(scores: list): f64 {
    var sum = 0
    for i in 0..=scores.len() {
        sum = sum + scores[i]
    }
    return sum as f64 / scores.len() as f64
}

print(average([10, 20, 30]))
```

The program stops with an index-out-of-bounds error. The code passed `blow check`,
so the types are fine; the value is wrong.

Step 1: add a print inside the loop.

```x
for i in 0..=scores.len() {
    print("i =", i, "len =", scores.len())
    sum = sum + scores[i]
}
```

The last printed line before the failure is:

```text
i = 3 len = 3
```

Step 2: form a hypothesis. A list of length 3 has valid indices 0, 1 and 2.
The loop uses `0..=scores.len()`, which includes 3. The upper bound is one too
large.

Step 3: fix it.

```x
for i in 0..scores.len() {
    sum = sum + scores[i]
}
```

The exclusive range stops before the length, so the last index is `len - 1`.

Step 4: test again.

```text
20
```

Step 5: test the empty list.

`average([])` now divides `0.0` by `0.0`, producing `nan`. That is a different
bug: the function has no defined average for an empty list. Add a guard:

```x
func average(scores: list): f64 {
    if scores.len() == 0 {
        return 0.0
    }

    var sum = 0
    for i in 0..scores.len() {
        sum = sum + scores[i]
    }
    return sum as f64 / scores.len() as f64
}
```

Returning `0.0` is a decision. Another valid decision is to throw an error, or to
return a payload enum with “no average”. The important part is that the behaviour
is explicit and tested.

Step 6: add a test for the empty list and one for a single element. A bug fixed
without a test tends to return.

## 0.15.9 Common beginner bugs

### Using `val` and then assigning

Symptom: `E0207: cannot assign to immutable binding`.

```x
val total = 0
total = total + 1
```

Fix: use `var total = 0` if it must change.

### Using `=` in a condition

Symptom: syntax error at the `=`.

```x
if x = 5 { ... }
```

Fix: `if x == 5`.

### Forgetting the update in a `while`

Symptom: the program hangs or prints forever.

```x
while i < 5 {
    print(i)
}
```

Fix: `i = i + 1` inside the loop, before any `continue` that could skip it.

### Off-by-one

Symptom: index out of bounds at the last iteration, or one item missing.

```x
for i in 0..=xs.len() { ... }
```

Fix: `0..xs.len()` for indices; `0..=n` only for inclusive numeric ranges.

### Popping or reading an empty list

Symptom: “list is empty” or index out of bounds.

Fix: check `len()` before `pop`, `first`, `last` or indexing.

### Adding to a missing map key

Symptom: `nil` arithmetic error.

```x
counts[key] = counts[key] + 1
```

Fix: initialise first:

```x
if !counts.has(key) {
    counts[key] = 0
}
counts[key] = counts[key] + 1
```

### Concatenating a string and a number

Symptom: runtime “cannot add values of different types”.

```x
print("total: " + total)
```

Fix: `print("total:", total)` or `"total: " + str(total)`.

### Integer division

Symptom: `1 / 2` is `0`.

Fix: cast one side to a float: `1 as f64 / 2.0`.

### Comparing floats exactly

Symptom: `0.1 + 0.2 == 0.3` is false.

Fix: compare with a tolerance.

### Forgetting `self.`

Symptom: undefined name inside a method.

```x
func sum(): i64 = x + y
```

Fix: `self.x + self.y`.

### Mutating a shared reference unexpectedly

Symptom: changing one variable changes another.

```x
val a = [1, 2]
val b = a
b.push(3)       // a also changes
```

Fix: copy explicitly if independence is required.

### Missing return

Symptom: a function returns the wrong value or `nil` on one path.

Fix: make every path return, or use a final return after the branches.

### Recursion without a base case

Symptom: stack overflow or the program never finishes.

Fix: add a stopping condition and ensure the argument moves toward it.

### Forgetting `await` or `join`

Symptom: a task or thread result is missing, or the program exits before the
work finishes.

Fix: await the task or join the thread.

### Reading a channel after close

Symptom: `nil` where a value was expected.

Fix: stop after the known number of receives, or check for `nil` and treat it as
end-of-stream.

### Catching too much

Symptom: a failure is hidden and the program continues with wrong data.

Fix: catch narrowly, handle the case, and do not swallow errors silently.

## 0.15.10 How to ask for help

A good question saves everyone time. Include:

1. **The smallest code that reproduces the problem.** Not the whole project.
2. **The exact command** you ran.
3. **The expected output** and **the actual output**.
4. **The full error message**, including the code and location.
5. **What you have already tried** and what happened.
6. **The environment**, if relevant: OS, compiler version, build flags.

A useful template:

```text
I expected: ...
I got: ...
Command: ./blow run repro.x
Error: scratch/repro.x:4:9: error[E0203]: ...
Minimal code:
    ...
I tried: ... and it produced ...
```

Avoid “it doesn't work”. Describe the difference between expected and actual.
Avoid pasting a screenshot of text; paste the text.

## 0.15.11 Exercises

Each program below has a bug. Find it, explain it, and fix it.

### Bug 1

```x
var i = 0
while i < 3 {
    print(i)
}
```

### Bug 2

```x
val total = 0
total = total + 1
print(total)
```

### Bug 3

```x
var x = 5
if x = 5 {
    print("five")
}
```

### Bug 4

```x
val xs = [1, 2, 3]
for i in 0..=xs.len() {
    print(xs[i])
}
```

### Bug 5

```x
val scores = {}
scores["ada"] = scores["ada"] + 1
```

### Bug 6

```x
class Point {
    x: i64
    y: i64
    func sum(): i64 = x + y
}
```

### Bug 7

```x
func add(a: i64, b: i64): i64 = a + b
print(add(1))
```

### Bug 8

```x
print("total: " + 42)
```

### Bug 9

```x
val xs = [1, 2, 3]
xs.reverse()
print(xs)
```

### Bug 10

```x
val t = spawn work(5)
print("done")
```

### Bug 11

```x
func average(xs: list): f64 {
    var sum = 0
    for x in xs {
        sum = sum + x
    }
    return sum as f64 / xs.len() as f64
}
print(average([]))
```

### Bug 12

```x
enum Color {
    Red
    Green
}

func name(c: Color): string {
    match c {
        Red { return "red" }
    }
    return "?"
}
```

## 0.15.12 What to remember

- Read the first diagnostic; file, line, column, code and message all matter.
- Fix the cause, not the symptom. Re-run after each change.
- Separate compile-time errors (`check`) from runtime values (`run`).
- Reduce to a minimal reproduction before guessing.
- Print labelled values and write trace tables.
- Test boundaries: zero, one, empty, negative, maximum, missing.
- Explain the code out loud; state the invariant each loop relies on.
- Bisect changes and inputs instead of changing random lines.
- Know the common bugs: `=` vs `==`, off-by-one, missing update, `val` reassignment,
  missing `self`, nil map values, string/number mixing, integer division, float
  equality, shared references, missing return, missing `await`.
- A bug is not fixed until there is a test that would have caught it.

Next: [chapter 1, what is a programming language?](01-what-is-a-language.md)
