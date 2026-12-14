# 0.12 Errors: when things go wrong

Programs fail. Input is malformed, a file is missing, a value is out of range, a
network request times out. Some failures are bugs to fix; others are conditions
the program must handle and report. X has two tools for the second kind: return
values such as `bool`, and exceptions with `throw`/`try`/`catch`.

## 0.12.1 Bugs and expected failures

A **bug** is a defect in the program: an index off by one, a missing `return`, a
wrong formula, a field that is never initialised. The right response is to fix
the code and add a test.

An **expected failure** is part of the problem: the user typed a negative age,
the file does not exist, the sensor is disconnected, the requested item is out of
stock. The program must detect it and choose a response.

Do not use exceptions to hide bugs. A caught index-out-of-bounds error is still a
bug; catching it usually turns a clear crash into a confusing wrong answer.
Use exceptions for conditions that are part of the contract.

> **In plain words.** A bug is “I wrote it wrong”. An expected failure is “the
> world is allowed to say no”. Handle the second; fix the first.

## 0.12.2 `throw`

`throw` raises an error value and immediately stops normal execution.

```x
func positive(n: i64): i64 {
    if n <= 0 {
        throw "value must be positive"
    }
    return n
}

print(positive(5))
```

Output:

```text
5
```

Calling `positive(0)` or `positive(-3)` throws. If nothing catches it, the program
stops with a runtime error showing the thrown value.

The thrown value is commonly a string. X does not require a special error type,
and it does not have typed exception classes. A string is enough for a small
program; for larger systems, use a stable prefix or code:

```x
throw "E_BALANCE: amount exceeds balance"
```

The prefix lets the catcher distinguish categories without parsing free-form
English. Keep messages useful to a human, but use a code for decisions.

## 0.12.3 `try` and `catch`

`try` runs a block and catches a thrown value.

```x
try {
    print(positive(3))
    print(positive(-1))
    print("not reached")
} catch e {
    print("caught:", e)
}
```

Output:

```text
3
caught: value must be positive
```

The `throw` inside `positive` unwinds the call, leaves the `try` block, and
transfers control to the `catch` block. The statement after the throw
(`print("not reached")`) never runs.

After the catch block finishes, execution continues after the whole
`try`/`catch`:

```x
try {
    throw "boom"
} catch e {
    print("caught:", e)
}
print("after")
```

Output:

```text
caught: boom
after
```

The `catch` variable (`e`) is bound to the thrown value. It exists only inside the
catch block.

## 0.12.4 Propagation through functions

An exception does not have to be caught by the function that threw it. It
propagates up the call stack until a matching `try` is found.

```x
func parse_positive(n: i64): i64 {
    if n <= 0 {
        throw "not positive"
    }
    return n
}

func double_positive(n: i64): i64 {
    return parse_positive(n) * 2
}

try {
    print(double_positive(4))
    print(double_positive(-2))
} catch e {
    print("caught:", e)
}
```

Output:

```text
8
caught: not positive
```

`parse_positive` throws, `double_positive` does not catch it, and the `try` in the
caller catches it. This is useful: low-level functions can report failure without
knowing how the caller wants to present it.

The alternative is to return a `bool` or a sentinel:

```x
func parse_positive(n: i64): bool {
    return n > 0
}
```

The caller must check the result and still obtain the value. Exceptions keep the
happy path straight; return values make every failure explicit at the call site.
Use the style that fits the function's contract.

## 0.12.5 Catching runtime range errors

Some runtime checks in X are implemented as catchable errors. Fixed-width range
checks and numeric casts are the main examples.

```x
try {
    var x: u8 = 255
    x = 256
} catch e {
    print("caught:", e)
}
```

Output:

```text
caught: integer out of range for u8: 256
```

A cast checks its destination:

```x
try {
    print(300 as u8)
} catch e {
    print("cast failed:", e)
}
```

Output:

```text
cast failed: integer out of range in cast
```

This lets a program validate untrusted numeric input without aborting.

Not every runtime failure is catchable. An index out of bounds or a division by
zero is a VM fault, not an exception. Treat those as bugs in the program's
invariants: check the index and the divisor before using them.

```x
func safe_divide(a: i64, b: i64): i64 {
    if b == 0 {
        throw "division by zero"
    }
    return a / b
}
```

The explicit check gives the caller a catchable, meaningful error instead of a VM
fault.

## 0.12.6 Validation with guard clauses

A **guard clause** checks a precondition and exits early. It keeps the main path
flat.

```x
func withdraw(balance: i64, amount: i64): i64 {
    if amount <= 0 {
        throw "amount must be positive"
    }
    if amount > balance {
        throw "insufficient funds"
    }
    return balance - amount
}
```

Using it:

```x
try {
    print("new balance:", withdraw(100, 30))
    print("new balance:", withdraw(100, 500))
} catch e {
    print("failed:", e)
}
```

Output:

```text
new balance: 70
failed: insufficient funds
```

The function has one job: compute the new balance or explain why it cannot.
Validation lives at the top, where a reader sees it first.

### Throw or return a bool?

Use `throw` when the caller cannot continue meaningfully without handling the
failure, or when the failure has a detailed reason. Use `bool` when failure is a
normal alternative and the caller will branch anyway.

```x
func try_withdraw(balance: i64, amount: i64): bool {
    if amount <= 0 || amount > balance {
        return false
    }
    return true
}
```

Both designs are valid. The important thing is consistency: do not return
`false` sometimes and throw for the same category of failure.

## 0.12.7 Cleanup and unwinding

When an exception propagates, X unwinds the call stack and releases runtime
resources such as locks. There is no `finally` block; cleanup that must always
run should be structured so the runtime can perform it.

```x
val counter = Shared(0)

try {
    counter.lock(func(x: i64): i64 {
        throw "inside lock"
        return x
    })
} catch e {
    print("caught:", e)
}

print("value:", counter.get())
```

Output:

```text
caught: inside lock
value: 0
```

The lock is released even though the callback threw. This is one reason to keep
resource ownership inside runtime primitives instead of manual acquire/release
pairs.

For ordinary data, there is no destructor to run. The garbage collector reclaims
unreachable lists and objects later. If an operation must leave a data structure
consistent, validate before mutating or restore the old value in the catch.

## 0.12.8 Nested `try`

A `try` can contain another `try`. The inner catch runs first if it matches; an
uncaught value continues outward.

```x
try {
    try {
        throw "inner"
    } catch e {
        print("inner caught:", e)
        throw "outer"
    }
} catch e {
    print("outer caught:", e)
}
```

Output:

```text
inner caught: inner
outer caught: outer
```

The second `throw` happens inside the inner catch block, which is inside the
outer `try`, so the outer catch receives it. This pattern is useful for adding
context:

```x
try {
    risky_operation()
} catch e {
    throw "while loading config: " + str(e)
}
```

Do not overuse wrapping. Every layer should add information, not just noise.

## 0.12.9 Exceptions in loops

A `try` inside a loop can handle one bad item and continue with the next.

```x
func check(n: i64): i64 {
    if n < 0 {
        throw "negative"
    }
    return n * 2
}

val values = [3, -1, 5, -2, 7]

for v in values {
    try {
        print("ok:", check(v))
    } catch e {
        print("skipped", v, "because", e)
    }
}
```

Output:

```text
ok: 6
skipped -1 because negative
ok: 10
skipped -2 because negative
ok: 14
```

This is a clean batch-processing pattern: one failure does not abort the whole
batch. If a failure should abort, move the `try` outside the loop.

Be careful with `continue` inside a `try`. It exits the try block and proceeds to
the loop's next iteration, as usual. The catch block only runs for a throw, not
for `continue` or `break`.

## 0.12.10 A retry loop

```x
var attempts = 0
var done = false

func flaky(n: i64): i64 {
    if n < 3 {
        throw "not ready"
    }
    return n * 10
}

while attempts < 5 && !done {
    attempts = attempts + 1
    try {
        print("result:", flaky(attempts))
        done = true
    } catch e {
        print("attempt", attempts, "failed:", e)
    }
}

print("done:", done, "attempts:", attempts)
```

Output:

```text
attempt 1 failed: not ready
attempt 2 failed: not ready
result: 30
done: true attempts: 3
```

The loop bounds the retries and the `done` flag stops after success. A retry loop
without a bound can spin forever on a permanent failure. Always include a limit,
a timeout, or both.

## 0.12.11 Error messages are for humans

A thrown string is an interface. Write it for the person who will read the log.

Good:

```x
throw "cannot open config: permission denied"
```

Less useful:

```x
throw "error"
```

A message should say what failed and, when possible, what to do or which value
was involved. Avoid leaking secrets such as passwords or keys.

For programmatic decisions, compare a stable code prefix rather than the prose:

```x
throw "E_NOT_FOUND: user 42"
```

Then a catcher can check `starts_with("E_NOT_FOUND")` if it needs to behave
differently. This is a convention; X has no built-in error code type.

## 0.12.12 AOT and the supported subset

The native C99 backend currently rejects `try`/`throw`. If you need the AOT path,
return a `bool`, a sentinel value, or a payload enum instead of an exception. The
VM path supports exceptions fully. Chapter 15 documents the exact boundary.

## 0.12.13 Common errors

### Catching everything and doing nothing

```x
try {
    risky()
} catch e {
    // ignore
}
```

This hides failures. If you catch, either handle the failure, add context and
rethrow, or log it and continue deliberately.

### Catching bugs as control flow

```x
try {
    print(xs[10])
} catch e {
    print("no item")
}
```

Index-out-of-bounds is a VM fault, not a catchable exception, and even if it
were, using it to test for absence is the wrong tool. Check `xs.len()` first.

### Using exceptions for ordinary branching

```x
try {
    if ready {
        throw "go"
    }
} catch e {
    print(e)
}
```

This is just an `if`. Exceptions are for exceptional flow, not for replacing a
boolean.

### Throwing a vague message

`"error"` tells the reader nothing. Include the operation and the value.

### Forgetting the catch variable

`catch` requires a name. `catch e` binds the value; `catch {` is not the syntax.

### Assuming all runtime errors are catchable

Range and cast checks are catchable; index, division by zero and similar VM
faults are not. Validate before the operation.

### Swallowing a failure and returning a wrong value

If a function cannot compute a result, do not return `0` or `""` unless that is a
documented sentinel. Throw or return an explicit failure value.

### A retry loop with no limit

A permanent failure retries forever. Bound the attempts and consider a delay
between them in a real system.

## 0.12.14 Exercises

1. Write `positive(n)` that throws for `n <= 0` and returns `n` otherwise.
2. Call it inside `try`/`catch` and print the caught value.
3. Write `parse_positive` and call it through another function; catch at the top.
4. Write `safe_divide` that throws on a zero divisor.
5. Catch a `u8` range error by assigning `256`.
6. Catch a bad cast with `300 as u8`.
7. Write a loop over `[3, -1, 5, -2]` that prints valid doubles and skips
   negatives with a catch.
8. Write a retry loop with at most five attempts.
9. Add context to a caught error by throwing a new string with the original.
10. Explain the difference between a bug and an expected failure.
11. Explain why `try { xs[10] } catch` is not a good way to test for an empty
    list.
12. Decide whether `withdraw` should throw or return `bool`. Justify your choice.

## 0.12.15 What to remember

- Bugs should be fixed; expected failures should be handled.
- `throw value` raises an error; `try`/`catch e` handles it.
- Exceptions propagate up the call stack until caught.
- `catch` runs only for a throw; normal flow continues after the block.
- Range checks and casts are catchable; index and division faults are VM faults.
- Guard clauses validate early and keep the happy path flat.
- Choose `throw` for detailed failure, `bool` for a simple alternative.
- Unwinding releases runtime resources such as locks; there is no `finally`.
- Do not swallow errors or use exceptions for ordinary branching.
- The AOT backend rejects exceptions; use return values there.

Next: [concurrency](t12-concurrency.md).
