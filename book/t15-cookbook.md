# 0.16 Cookbook: small programs with expected output

This chapter is a bank of complete, runnable examples. Each one is small enough
to read in one screen and prints a deterministic result. Use it to check your
understanding, to copy a starting point, or to practise changing one thing at a
time.

How to use it:

1. Read the code and predict the output **before** running.
2. Run it with `./blow run scratch/example.x`.
3. Change one value. Predict again.
4. Break it on purpose (remove a guard, change `<` to `<=`) and read the error.
5. Type it from scratch instead of copying; typing catches small assumptions.

All examples use only features already explained in Part 0.

## 0.16.1 Numbers

### Sum from 1 to n

```x
var n = 10
var sum = 0

for i in 1..=n {
    sum = sum + i
}

print(sum)
```

Output:

```text
55
```

### Average with an empty-list guard

```x
func average(values: list): f64 {
    if values.len() == 0 {
        return 0.0
    }

    var sum = 0
    for v in values {
        sum = sum + v
    }
    return sum as f64 / values.len() as f64
}

print(average([10, 20, 30]))
print(average([]))
```

Output:

```text
20
0
```

### Maximum of three numbers

```x
var a = 9
var b = 4
var c = 17

var max = a
if b > max {
    max = b
}
if c > max {
    max = c
}

print(max)
```

Output:

```text
17
```

### Even or odd

```x
func is_even(n: i64): bool = n % 2 == 0

print(is_even(10), is_even(7), is_even(-3))
```

Output:

```text
true false false
```

### Factorial with a loop

```x
func factorial(n: i64): i64 {
    var result = 1
    var i = 2

    while i <= n {
        result = result * i
        i = i + 1
    }
    return result
}

print(factorial(6))
```

Output:

```text
720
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

### FizzBuzz, 1 to 15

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

Output:

```text
1
2
Fizz
4
Buzz
Fizz
7
8
Fizz
Buzz
11
Fizz
13
14
FizzBuzz
```

### Seconds to hours, minutes, seconds

```x
var total = 3725

var hours = total / 3600
var rest = total % 3600
var minutes = rest / 60
var seconds = rest % 60

print(hours, "h", minutes, "m", seconds, "s")
```

Output:

```text
1 h 2 m 5 s
```

### Reverse the digits of a number

```x
var n = 98765
var reversed = 0

while n > 0 {
    val digit = n % 10
    reversed = reversed * 10 + digit
    n = n / 10
}

print(reversed)
```

Output:

```text
56789
```

### Bit flags

```x
const READ: i64 = 1 << 0
const WRITE: i64 = 1 << 1
const EXEC: i64 = 1 << 2

var permissions = READ | WRITE

print((permissions & READ) != 0)
print((permissions & EXEC) != 0)

permissions = permissions | EXEC
print((permissions & EXEC) != 0)
```

Output:

```text
true
false
true
```

## 0.16.2 Strings

### Normalise a command

```x
var raw = "  GeT: /health  "
val clean = raw.trim()
val upper = clean.upper()

if upper.starts_with("GET:") {
    val target = clean.split(":")[1].trim()
    print("ok", target)
} else {
    print("bad command")
}
```

Output:

```text
ok /health
```

### Split a CSV line

```x
val line = "ada,36,london"
val parts = line.split(",")

print(parts[0], parts[1], parts[2])
print(parts.len())
```

Output:

```text
ada 36 london
3
```

### Count word occurrences

```x
val text = "the cat and the dog and the bird"
val words = text.split(" ")
var counts = {}

for word in words {
    if !counts.has(word) {
        counts[word] = 0
    }
    counts[word] = counts[word] + 1
}

print(counts["the"], counts["and"], counts["cat"])
```

Output:

```text
3 2 1
```

### Join a list into a sentence

```x
val names = ["Ada", "Grace", "Linus"]
print(names.join(", "))
```

Output:

```text
Ada, Grace, Linus
```

### A simple email-shaped check

```x
func looks_like_email(s: string): bool {
    val t = s.trim()
    return t.contains("@") && t.contains(".") &&
           !t.starts_with("@") && !t.ends_with("@")
}

print(looks_like_email("ada@example.com"))
print(looks_like_email("nope"))
```

Output:

```text
true
false
```

This is a shape check, not a full email validator. Real validation belongs at the
boundary and must handle far more cases.

### Reverse words

```x
val words = "one two three".split(" ")
print(words.reverse().join(" "))
```

Output:

```text
three two one
```

### Parse `key=value`

```x
val line = "name=Ada"
val parts = line.split("=")

if parts.len() == 2 {
    print(parts[0], "->", parts[1])
} else {
    print("bad pair")
}
```

Output:

```text
name -> Ada
```

## 0.16.3 Lists and maps

### Sum and maximum

```x
val values = [4, 19, 7, 12]
var sum = 0
var max = values[0]

for v in values {
    sum = sum + v
    if v > max {
        max = v
    }
}

print("sum:", sum, "max:", max)
```

Output:

```text
sum: 42 max: 19
```

### Filter even numbers

```x
func evens(values: list): list {
    var out = []
    for v in values {
        if v % 2 == 0 {
            out.push(v)
        }
    }
    return out
}

print(evens([1, 2, 3, 4, 5, 6]))
```

Output:

```text
[2, 4, 6]
```

### Copy a list

```x
func copy_list(values: list): list {
    var out = []
    for v in values {
        out.push(v)
    }
    return out
}

val a = [1, 2]
val b = copy_list(a)
b.push(3)

print(a)
print(b)
```

Output:

```text
[1, 2]
[1, 2, 3]
```

### Remove a value by building a new list

```x
func without(values: list, target: i64): list {
    var out = []
    for v in values {
        if v != target {
            out.push(v)
        }
    }
    return out
}

val xs = [10, 20, 30, 20]
print(without(xs, 20))
print(xs)
```

Output:

```text
[10, 30]
[10, 20, 30, 20]
```

### Find an index

```x
func index_of(values: list, target: i64): i64 {
    var i = 0
    for v in values {
        if v == target {
            return i
        }
        i = i + 1
    }
    return -1
}

print(index_of([4, 7, 9], 7))
print(index_of([4, 7, 9], 3))
```

Output:

```text
1
-1
```

### Bubble sort

```x
var xs = [5, 2, 9, 1]
var i = 0

while i < xs.len() {
    var j = 0
    while j + 1 < xs.len() {
        if xs[j] > xs[j + 1] {
            val tmp = xs[j]
            xs[j] = xs[j + 1]
            xs[j + 1] = tmp
        }
        j = j + 1
    }
    i = i + 1
}

print(xs)
```

Output:

```text
[1, 2, 5, 9]
```

### Group words by length

```x
var groups = {}

for word in ["a", "to", "cat", "dog", "bird"] {
    val n = word.len()
    if !groups.has(n) {
        groups[n] = []
    }
    groups[n].push(word)
}

for length, words in groups {
    print(length, words)
}
```

Output:

```text
1 [a]
2 [to]
3 [cat, dog]
4 [bird]
```

### Look up a key safely

```x
val ages = { ada: 36, grace: 85 }

print(ages.has("ada"))
print(ages["ada"])

if ages.has("bob") {
    print(ages["bob"])
} else {
    print("bob is missing")
}
```

Output:

```text
true
36
bob is missing
```

### Count values in a map

```x
val votes = ["red", "blue", "red", "green", "blue", "red"]
var tally = {}

for vote in votes {
    if !tally.has(vote) {
        tally[vote] = 0
    }
    tally[vote] = tally[vote] + 1
}

print(tally["red"], tally["blue"], tally["green"])
```

Output:

```text
3 2 1
```

## 0.16.4 Classes

### Counter

```x
class Counter {
    n: i64

    func bump(): i64 {
        self.n = self.n + 1
        return self.n
    }

    func get(): i64 = self.n
}

var c = Counter(n: 0)
c.bump()
c.bump()
print(c.get())
```

Output:

```text
2
```

### Stack

```x
class Stack {
    items: list

    func push(v: i64): bool {
        self.items.push(v)
        return true
    }

    func pop(): i64 = self.items.pop()

    func size(): i64 = self.items.len()
}

var s = Stack(items: [])
s.push(10)
s.push(20)
print(s.pop(), s.size())
```

Output:

```text
20 1
```

### Bank account with validation

```x
class Account {
    owner: string
    balance: i64

    func deposit(amount: i64): bool {
        if amount <= 0 {
            return false
        }
        self.balance = self.balance + amount
        return true
    }

    func withdraw(amount: i64): bool {
        if amount <= 0 || amount > self.balance {
            return false
        }
        self.balance = self.balance - amount
        return true
    }
}

var a = Account(owner: "Ada", balance: 100)
a.deposit(50)
a.withdraw(30)
a.withdraw(500)

print(a.balance)
```

Output:

```text
120
```

### Point distance squared

```x
class Point {
    x: i64
    y: i64

    func distance_squared(other: Point): i64 {
        val dx = self.x - other.x
        val dy = self.y - other.y
        return dx * dx + dy * dy
    }
}

val a = Point(x: 0, y: 0)
val b = Point(x: 3, y: 4)
print(a.distance_squared(b))
```

Output:

```text
25
```

### Inventory

```x
class Inventory {
    items: list

    func add(name: string): bool {
        self.items.push(name)
        return true
    }

    func has(name: string): bool = self.items.contains(name)

    func size(): i64 = self.items.len()
}

var inv = Inventory(items: [])
inv.add("apple")
inv.add("pear")

print(inv.size(), inv.has("pear"), inv.has("plum"))
```

Output:

```text
2 true false
```

## 0.16.5 Enums, match and interfaces

### Traffic light

```x
enum Light {
    Red
    Green
    Yellow
}

func next(light: Light): Light {
    match light {
        Red { return Green }
        Green { return Yellow }
        Yellow { return Red }
    }
    return Red
}

var light = Light.Red
for i in 0..4 {
    print(light)
    light = next(light)
}
```

Output:

```text
Light.Red
Light.Green
Light.Yellow
Light.Red
```

### Command with payload

```x
enum Command {
    Add(i64)
    Reset
    Stop
}

func run(c: Command): string {
    match c {
        Add(n) { return "add " + str(n) }
        Reset { return "reset" }
        Stop { return "stop" }
    }
    return "?"
}

print(run(Command.Add(5)))
print(run(Command.Reset))
print(run(Command.Stop))
```

Output:

```text
add 5
reset
stop
```

### Result type

```x
enum Result {
    Ok(i64)
    Err(string)
}

func show(r: Result): string {
    match r {
        Ok(n) { return "ok:" + str(n) }
        Err(message) { return "err:" + message }
    }
    return "?"
}

print(show(Result.Ok(7)))
print(show(Result.Err("bad input")))
```

Output:

```text
ok:7
err:bad input
```

### Interface with two implementations

```x
interface Shape {
    func area(): i64
    func name(): string
}

class Rect from Shape {
    w: i64
    h: i64

    func area(): i64 = self.w * self.h
    func name(): string = "rect"
}

class Square from Shape {
    side: i64

    func area(): i64 = self.side * self.side
    func name(): string = "square"
}

func describe(s: Shape): string {
    return s.name() + ":" + str(s.area())
}

val r: Shape = Rect(w: 2, h: 3)
val q: Shape = Square(side: 4)

print(describe(r))
print(describe(q))
```

Output:

```text
rect:6
square:16
```

## 0.16.6 Errors

### Validate a value

```x
func positive(n: i64): i64 {
    if n <= 0 {
        throw "must be positive"
    }
    return n
}

try {
    print(positive(3))
    print(positive(-1))
} catch e {
    print("caught:", e)
}
```

Output:

```text
3
caught: must be positive
```

### Retry with a limit

```x
func flaky(n: i64): i64 {
    if n < 3 {
        throw "not ready"
    }
    return n * 10
}

var attempts = 0
var done = false

while attempts < 5 && !done {
    attempts = attempts + 1
    try {
        print(flaky(attempts))
        done = true
    } catch e {
        print("attempt", attempts, "failed")
    }
}

print("attempts:", attempts)
```

Output:

```text
attempt 1 failed
attempt 2 failed
30
attempts: 3
```

### Catch a range error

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

## 0.16.7 Concurrency

### Task result is cached

```x
var calls = 0

func work(x: i64): i64 {
    calls = calls + 1
    return x * 2
}

val t = spawn work(5)
print("before:", calls)
print("first:", t.await())
print("second:", t.await(), "calls:", calls)
```

Output:

```text
before: 0
first: 10
second: 10 calls: 1
```

### Shared counter with two threads

```x
func bump(counter: Shared, n: i64): i64 {
    var i = 0
    while i < n {
        counter.add(1)
        i = i + 1
    }
    return n
}

val counter = Shared(0)
val a = thread bump(counter, 50)
val b = thread bump(counter, 50)

print(a.join(), b.join())
print(counter.get())
```

Output:

```text
50 50
100
```

### Producer and consumer

```x
func produce(ch: channel, n: i64): i64 {
    var i = 0
    while i < n {
        ch.send(i)
        i = i + 1
    }
    return n
}

val ch = channel(2)
val t = thread produce(ch, 4)

var sum = 0
var i = 0
while i < 4 {
    sum = sum + ch.recv()
    i = i + 1
}

print(sum, t.join())
```

Output:

```text
6 4
```

## 0.16.8 A small report program

Combine maps, strings and iteration to produce a frequency report.

```x
val text = "red blue red green blue red"
val words = text.split(" ")
var counts = {}

for word in words {
    if !counts.has(word) {
        counts[word] = 0
    }
    counts[word] = counts[word] + 1
}

print("word frequency")
for word, count in counts {
    print(word + ":", count)
}
```

Output:

```text
word frequency
red: 3
blue: 2
green: 1
```

Change the text and predict the new report. Then sort the keys by writing a
simple insertion sort over `counts.keys()` and print in alphabetical order.

## 0.16.9 What to remember

- A cookbook is for active practice: predict, run, change, break, fix.
- Keep examples small enough to trace by hand.
- Every example has one idea; do not combine three new ideas in one test.
- Expected output is part of the specification.
- If the output differs, find the first line that differs, then the first variable
  that differs.
- Reuse the shapes: accumulator, filter, count, group, validate, retry.
- The next time you need a program, start from the closest example and adapt it.

Next: [chapter 1, what is a programming language?](01-what-is-a-language.md)
