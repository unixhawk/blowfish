# 0.8 Functions: naming a piece of work

A function is a named block of code with inputs and, usually, one output. It is
the main tool for turning a long program into pieces a human can hold in their
head. This chapter covers declaration, parameters, return values, scope, the call
stack, recursion and the mistakes that make functions confusing.

## 0.8.1 Why functions

Compare two versions of the same calculation.

Without functions:

```x
var a = 3
var b = 4
var sum1 = a + b
var square1 = sum1 * sum1

var c = 10
var d = 12
var sum2 = c + d
var square2 = sum2 * sum2

print(square1, square2)
```

With a function:

```x
func square_of_sum(x: i64, y: i64): i64 {
    val sum = x + y
    return sum * sum
}

print(square_of_sum(3, 4))
print(square_of_sum(10, 12))
```

The second version names the idea (`square_of_sum`), states the inputs and the
output, and removes duplication. If the formula changes, there is one place to
change it.

Functions give you four things:

- **reuse**: write the logic once, call it many times;
- **naming**: a good name explains intent;
- **isolation**: locals do not leak into the caller;
- **testing**: a function with clear inputs and outputs can be checked alone.

> **In plain words.** A function is a recipe with a name. You hand it ingredients
> (arguments), it does one job, and it gives you back a result (the return
> value). You do not need to reread the recipe every time you cook.

## 0.8.2 Declaring a function

```x
func add(a: i64, b: i64): i64 {
    return a + b
}
```

Read it in pieces:

- `func` introduces a function;
- `add` is the name;
- `(a: i64, b: i64)` is the parameter list: two parameters, both `i64`;
- `: i64` after the closing parenthesis is the return type;
- `{ ... }` is the body;
- `return` produces the result and exits the function.

A function with no useful result can omit the return type:

```x
func greet(name: string) {
    print("Hello,", name)
}

greet("Ada")
```

Output:

```text
Hello, Ada
```

This function is called for its effect (printing), not for a value. X does not
have a `void` keyword; omitting the return type is enough.

### Expression bodies

If the body is a single expression, use `=` instead of braces and `return`:

```x
func add(a: i64, b: i64): i64 = a + b
func twice(x: i64): i64 = x * 2
func is_adult(age: i64): bool = age >= 18
```

This is not a different kind of function; it is a shorter spelling. Use it when
the whole body fits on one line and reads clearly. Use braces when there are
multiple statements or a comment is needed.

### Return type inference

The return type can be omitted when X can infer it:

```x
func twice(x: i64) = x * 2
```

The inferred type is `i64`, from the expression. Inference is convenient for
tiny helpers, but explicit return types are better for anything a reader will
call from elsewhere: the contract is visible at the declaration.

## 0.8.3 Parameters and arguments

A **parameter** is the name inside the function. An **argument** is the value at
the call site.

```x
func add(a: i64, b: i64): i64 = a + b

val x = 3
val y = 4
val result = add(x, y)
print(result)
```

- `a` and `b` are parameters;
- `x` and `y` are arguments;
- the call `add(x, y)` evaluates the arguments and binds them to the parameters.

The number and types must match:

```x
// add(1)             // error: wrong number of arguments
// add(1, 2, 3)       // error: wrong number of arguments
// add("1", 2)        // error: type mismatch
```

X does not have function overloading: two functions cannot share a name and
differ only in parameter types. Give each function a distinct name.

### Arguments are evaluated before the call

```x
func show(a: i64, b: i64) {
    print(a, b)
}

show(1 + 1, 2 * 3)
```

Output:

```text
2 6
```

The arguments are computed first, then bound to `a` and `b`. The order is left to
right.

### Parameters are local bindings

Parameters behave like local variables initialised by the caller. Assigning to a
parameter changes only the local copy:

```x
func double_in_place(n: i64) {
    n = n * 2
    print("inside:", n)
}

var value = 5
double_in_place(value)
print("outside:", value)
```

Output:

```text
inside: 10
outside: 5
```

The caller's `value` is unchanged. This is **pass by value** for primitives.

Strings behave the same way because they are immutable:

```x
func add_bang(s: string): string {
    s = s + "!"
    return s
}

var name = "hi"
val louder = add_bang(name)
print(name, louder)
```

Output:

```text
hi hi!
```

Lists, maps and class instances are references. Passing one copies the
reference, not the contents, so changes through the reference are visible to the
caller:

```x
func add_item(xs: list) {
    xs.push(99)
}

var values = [1, 2]
add_item(values)
print(values)
```

Output:

```text
[1, 2, 99]
```

If you do not want the caller to see a change, build a copy inside the function
or return a new collection instead of mutating the argument.

## 0.8.4 Return values

`return` does two things:

1. computes the value of the call;
2. exits the function immediately.

```x
func absolute(n: i64): i64 {
    if n < 0 {
        return -n
    }
    return n
}

print(absolute(-7))
print(absolute(4))
```

Output:

```text
7
4
```

The first `return` exits before the second one is reached when `n` is negative.
This is a **guard clause**: handle the exceptional case early, then let the
normal path continue.

A return can appear inside a loop:

```x
func first_even(xs: list): i64 {
    for x in xs {
        if x % 2 == 0 {
            return x
        }
    }
    return -1
}

print(first_even([3, 5, 8, 9]))
```

Output:

```text
8
```

The function returns as soon as it finds an even number. The `-1` at the end is
the “not found” result. Returning a special value is a simple convention; a
payload enum or an `any` value can express “found or not” more precisely, as
chapter 0.11 shows.

### A function with no return type returns no useful value

```x
func log(message: string) {
    print("[log]", message)
}

log("started")
```

You can call it as a statement. Do not rely on its result. If you need a value,
declare a return type and return one on every path.

### Every path should return a value

When a return type is explicit, make sure all paths produce a value:

```x
func sign(n: i64): i64 {
    if n > 0 {
        return 1
    } else if n < 0 {
        return -1
    } else {
        return 0
    }
}
```

This version is clearer than relying on a fall-through return. If a path has no
`return`, the result is not what you intended, even if the verifier does not
always catch it.

> **Gotcha.** `return` is not `print`. Printing a value does not return it.
> `print(x); return` returns nothing. `return x` returns `x`.

## 0.8.5 The call stack

When a function calls another function, the runtime needs to remember where to
return and what the caller's locals are. It uses a **stack** of **frames**.

```x
func add(a: i64, b: i64): i64 {
    return a + b
}

func average(a: i64, b: i64): f64 {
    val sum = add(a, b)
    return sum as f64 / 2.0
}

print(average(3, 4))
```

The call sequence is:

```text
main frame
  average frame: a=3, b=4, sum=?
    add frame: a=3, b=4
    add returns 7
  average continues: sum=7
  average returns 3.5
main prints 3.5
```

A frame typically holds:

- the arguments;
- the local variables;
- the return address (where to continue in the caller);
- temporary values for expressions.

The stack grows on calls and shrinks on returns. This is why locals disappear
when a function returns: their frame is gone. It is also why deep recursion can
exhaust the stack.

You do not manage frames manually in X. But the model explains:

- why a local name in one function does not clash with the same name in another;
- why recursion works: each call gets its own frame;
- why a returned list or class survives: the value is on the heap and the caller
  receives a reference;
- why a stack overflow is possible with runaway recursion.

## 0.8.6 Scope inside functions

A function has its own scope. Parameters and locals are visible from their
declaration to the end of the function body.

```x
var total = 100

func demo() {
    var total = 1
    print("local:", total)
}

demo()
print("global:", total)
```

Output:

```text
local: 1
global: 100
```

The local `total` shadows the global inside `demo`. Without the local
declaration, the function would see and could modify the global:

```x
var total = 0

func add_to_total(n: i64) {
    total = total + n
}

add_to_total(5)
add_to_total(7)
print(total)
```

Output:

```text
12
```

This works because `total` is a top-level binding visible to the function. Use
this sparingly. A function that silently changes globals is harder to test and
reason about than one that takes arguments and returns a result.

## 0.8.7 Recursion

A recursive function calls itself. Every recursion needs:

- a **base case** that returns without calling itself;
- a **recursive case** that makes progress toward the base case.

Factorial:

```x
func factorial(n: i64): i64 {
    if n <= 1 {
        return 1
    }
    return n * factorial(n - 1)
}

print(factorial(5))
```

Output:

```text
120
```

Trace:

```text
factorial(5)
= 5 * factorial(4)
= 5 * (4 * factorial(3))
= 5 * (4 * (3 * factorial(2)))
= 5 * (4 * (3 * (2 * factorial(1))))
= 5 * (4 * (3 * (2 * 1)))
= 120
```

Each call waits for the next one to return. The stack holds one frame per active
call. The base case stops the descent, and the multiplications happen on the way
back up.

Countdown:

```x
func countdown(n: i64) {
    if n <= 0 {
        print("liftoff")
        return
    }
    print(n)
    countdown(n - 1)
}

countdown(3)
```

Output:

```text
3
2
1
liftoff
```

This is recursion for its own sake; a loop is simpler. Use recursion when the
problem is naturally recursive: trees, nested structures, divide-and-conquer,
parsing.

### Fibonacci: recursion can be expensive

```x
func fib(n: i64): i64 {
    if n < 2 {
        return n
    }
    return fib(n - 1) + fib(n - 2)
}

print(fib(10))
```

Output:

```text
55
```

This is correct but wasteful: `fib(10)` recomputes the same subproblems many
times, and the number of calls grows exponentially. `fib(30)` already takes a
noticeable time. A loop or a cache is a better tool for this problem. Recursion
is not automatically faster or more elegant.

### Recursion depth

Every active call uses a frame. A recursion that never reaches its base case, or
one that goes thousands of levels deep, can exhaust the stack. The host bounds
the depth; the exact limit is an implementation detail. If you see a stack
overflow, check the base case and the direction of progress first.

**Gotcha:** a recursive function that forgets to change the argument calls
itself forever.

```x
func bad(n: i64): i64 {
    if n == 0 { return 0 }
    return bad(n)      // n never changes
}
```

## 0.8.8 Pure functions and side effects

A **pure function** depends only on its arguments and produces no side effects.
It returns the same result for the same inputs.

```x
func square(x: i64): i64 = x * x
```

A function with **side effects** prints, writes a file, mutates a global, changes
an argument, or talks to a device.

```x
func log_square(x: i64): i64 {
    print("squaring", x)
    return x * x
}
```

Pure functions are easier to test, reuse and reason about. Side effects are
sometimes necessary. Keep them at the edges of your program: input, output,
hardware, logging. Keep the core calculations pure when you can.

A useful rule: a function name should say whether it returns a value or performs
an action. `calculate_total` returns; `print_total` performs. `update_scores`
mutates; `sorted_scores` returns a new list.

## 0.8.9 Decomposition: building with functions

Suppose you need to compute a student's average and decide whether they passed.

```x
func average(scores: list): f64 {
    if scores.len() == 0 {
        return 0.0
    }

    var sum = 0
    for score in scores {
        sum = sum + score
    }
    return sum as f64 / scores.len() as f64
}

func passed(scores: list): bool {
    return average(scores) >= 60.0
}

val alice = [72, 85, 91]
val bob = [40, 55, 58]

print("alice:", average(alice), passed(alice))
print("bob:", average(bob), passed(bob))
```

Output:

```text
alice: 82.6667 true
bob: 51 false
```

The program is now a set of named ideas. `passed` does not know how the average
is computed; it depends on the contract. If the averaging rule changes, only
`average` changes. This is decomposition: split a problem at boundaries that
have names.

Guard clauses make functions flatter:

```x
func classify(age: i64): string {
    if age < 0 {
        return "invalid"
    }
    if age < 13 {
        return "child"
    }
    if age < 20 {
        return "teen"
    }
    if age < 65 {
        return "adult"
    }
    return "senior"
}
```

Each condition handles one case and returns. There is no deep nesting, and the
order is easy to check.

## 0.8.10 Functions that return classes and collections

Functions can return any value, including a class instance or a list.

```x
class Point {
    x: i64
    y: i64
}

func origin(): Point = Point(x: 0, y: 0)

func shifted(p: Point, dx: i64): Point {
    return Point(x: p.x + dx, y: p.y)
}

val o = origin()
val q = shifted(o, 3)
print(o.x, q.x)
```

Output:

```text
0 3
```

`shifted` returns a new `Point`; it does not modify `o`. This style, returning a
new value instead of mutating, is often easier to test. It can allocate more, so
use mutation when the object is large and the change is local.

A function that returns a list:

```x
func evens(limit: i64): list {
    var result = []
    for i in 0..=limit {
        if i % 2 == 0 {
            result.push(i)
        }
    }
    return result
}

print(evens(10))
```

Output:

```text
[0, 2, 4, 6, 8, 10]
```

The local `result` disappears when the function returns, but the list it refers
to is returned and stays alive.

## 0.8.11 Functions as values

X allows functions to be stored in variables and passed around. The short form
uses `func` or `fn`.

```x
val double = func(x: i64): i64 = x * 2
print(double(21))
```

Output:

```text
42
```

A function value captures the variables it uses from the enclosing scope:

```x
func make_adder(n: i64): any {
    return func(x: i64): i64 = x + n
}

val add10 = make_adder(10)
print(add10(5))
```

Output:

```text
15
```

Closures capture by value. X's closure support is deliberately limited: assignment
to a captured local is rejected, and captures beyond one lexical level are
rejected. Treat closures as a tool for small callbacks, not as a replacement for
classes. Chapter 10 covers the full rules.

## 0.8.12 Worked examples

### Add two numbers

```x
func add(a: i64, b: i64): i64 = a + b
print(add(2, 3))
```

### Maximum of two

```x
func max2(a: i64, b: i64): i64 {
    if a > b {
        return a
    }
    return b
}

print(max2(3, 9))
```

### Maximum of three, composed

```x
func max3(a: i64, b: i64, c: i64): i64 {
    return max2(max2(a, b), c)
}

print(max3(4, 19, 7))
```

Composition: build a small function, then reuse it. This is easier to test than
one giant expression.

### Absolute value

```x
func absolute(n: i64): i64 {
    if n < 0 {
        return -n
    }
    return n
}
```

### Power by repeated multiplication

```x
func power(base: i64, exponent: i64): i64 {
    var result = 1
    var i = 0
    while i < exponent {
        result = result * base
        i = i + 1
    }
    return result
}

print(power(2, 10))
```

Output:

```text
1024
```

This assumes a non-negative exponent. For negative exponents you need a float
result and a different formula.

### Greatest common divisor

```x
func gcd(a: i64, b: i64): i64 {
    var x = a
    var y = b

    while y != 0 {
        val remainder = x % y
        x = y
        y = remainder
    }
    return x
}

print(gcd(48, 18))
```

Output:

```text
6
```

Euclid's algorithm is a good example of a loop whose progress is not a simple
counter. Each iteration replaces `(x, y)` with `(y, x % y)`. The remainder is
strictly smaller than `y`, so the loop must terminate.

### Prime test

```x
func is_prime(n: i64): bool {
    if n < 2 {
        return false
    }

    var d = 2
    while d * d <= n {
        if n % d == 0 {
            return false
        }
        d = d + 1
    }
    return true
}

print(is_prime(29), is_prime(30))
```

Output:

```text
true false
```

## 0.8.13 Common errors

### Wrong number of arguments

```x
func add(a: i64, b: i64): i64 = a + b
// add(1)
```

The verifier reports a wrong-arity error. Count the parameters.

### Wrong argument type

```x
// add("one", 2)
```

The verifier reports a type mismatch. Convert the value explicitly if that is
what you mean.

### Calling an undefined function

```x
// prnt("hi")
```

`E0202: undefined function`. Check the spelling; a typo is not automatically
corrected.

### Forgetting to return

```x
func sign(n: i64): i64 {
    if n >= 0 {
        return 1
    }
    // missing negative case
}
```

The result for negative `n` is not what you intended. Make every path explicit.

### Returning the wrong type

```x
// func bad(): i64 = "hello"
```

The return type and the expression disagree. The verifier reports a type
mismatch.

### Recursion without a base case

```x
func down(n: i64) {
    print(n)
    down(n - 1)
}
```

This runs until the stack is exhausted. Add a stopping condition.

### Assuming a primitive argument is changed

```x
func double(n: i64) {
    n = n * 2
}
```

The caller's value does not change. Return the new value instead.

### Assuming a class argument is copied

```x
func move(p: Point) {
    p.x = p.x + 1
}
```

The caller's `Point` is changed, because the argument is a reference. If you
want a copy, construct a new object.

### Using a local outside its function

```x
func f() {
    val x = 1
}
// print(x)
```

`E0201: undefined name`. Function locals are not visible outside.

## 0.8.14 Exercises

1. Write `add`, `subtract`, `multiply` and `divide` functions for integers.
2. Write `max2` and use it to build `max3`.
3. Write `absolute` and test it with `-7`, `0` and `4`.
4. Write `power(base, exponent)` with a loop.
5. Write `factorial` recursively and iteratively. Compare the results for 5.
6. Write `gcd` and test `(48, 18)`, `(17, 5)` and `(0, 9)`.
7. Write `is_prime` and print the primes below 30.
8. Write `average(scores)` for a list of integers. Handle the empty list.
9. Write `passed(scores)` using `average`.
10. Write `evens(limit)` returning a list.
11. Explain the difference between a parameter and an argument.
12. Explain why changing a primitive parameter does not change the caller's
    value, but changing a class field does.
13. Trace `factorial(4)` by hand. How many frames are active at the deepest
    point?
14. Write a recursive countdown. Then write it with a loop. Which is clearer?
15. Fix a function that forgets its base case.

## 0.8.15 What to remember

- A function has a name, parameters, an optional return type and a body.
- `return` produces a value and exits immediately.
- Expression bodies (`= expr`) are shorthand for a single return.
- Arguments are evaluated before the call and bound to parameters.
- Primitives and strings are passed by value; lists, maps and classes by
  reference.
- Each call gets a stack frame; locals disappear when it returns.
- Recursion needs a base case and progress toward it.
- Pure functions are easier to test; keep side effects at the edges.
- Guard clauses flatten nested conditions.
- X has no function overloading; use distinct names.
- Closures exist but are deliberately limited.

Next: [lists and maps](t08-collections.md).
