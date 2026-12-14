# 0.11 Enums, match and interfaces

Enums give names to a fixed set of possibilities. `match` lets a program inspect
those possibilities safely. Interfaces let unrelated classes satisfy the same
contract without inheritance. Together they replace a lot of string comparisons
and nested `if` chains with code the compiler can check.

## 0.11.1 Why enums

Suppose a traffic light has three states. With strings:

```x
var light = "red"

if light == "red" {
    print("stop")
} else if light == "green" {
    print("go")
} else if light == "yellow" {
    print("caution")
} else {
    print("unknown")
}
```

Nothing stops a typo such as `"gren"`, and nothing tells you that you forgot a
state. An enum makes the set explicit:

```x
enum Light {
    Red
    Green
    Yellow
}

var light = Light.Red
print(light)
```

Output:

```text
Light.Red
```

The value is one of the declared variants or nothing else. A typo is a compile
error, and `match` can require every variant to be handled.

> **In plain words.** An enum is a menu with a fixed list of choices. You cannot
> order something that is not on the menu.

## 0.11.2 Simple enums

```x
enum Color {
    Red
    Green
    Blue
}

val c = Color.Green
print(c)
print(c == Color.Green)
print(c == Color.Red)
```

Output:

```text
Color.Green
true
false
```

Variants are accessed as `EnumName.Variant`. They are values of the enum type.
They are not strings and they are not arbitrary integers.

### Enums with an explicit base

An enum can declare an integer base and explicit discriminants:

```x
enum State: u8 {
    Idle
    Running
    Fault = 0xFF
}

print(State.Idle, State.Running, State.Fault)
```

Output:

```text
State.Idle State.Running State.Fault
```

Printing shows the enum name and variant, not the numeric discriminant. The base
and discriminants matter for layout, hardware registers and C interop; they do not
turn the enum into an integer in normal code. Do not do arithmetic on enum values
unless the language explicitly supports it.

## 0.11.3 Payload enums

A variant can carry data. This is how X represents “one of several shapes, each
with its own information”.

```x
enum Event {
    Tick(i64)
    Pin(i64)
    Fault
}

val a = Event.Tick(4)
val b = Event.Fault

print(a)
print(b)
```

Output:

```text
Event.Tick(4)
Event.Fault
```

`Event.Tick(4)` constructs a `Tick` variant carrying the integer `4`.
`Event.Fault` has no payload.

A payload enum is useful for:

- parser tokens: number, identifier, operator;
- protocol messages: request, response, error;
- UI events: click with coordinates, key press with a code;
- results: success with a value, failure with a reason;
- state machines: idle, running with progress, failed with a code.

## 0.11.4 `match`

`match` selects an arm by shape and binds payloads.

```x
func describe(e: Event): string {
    match e {
        Tick(n) {
            if n > 10 {
                return "big tick"
            }
            return "tick"
        }
        Pin(n) {
            return "pin " + str(n)
        }
        Fault {
            return "fault"
        }
    }
    return "?"
}

print(describe(Event.Tick(4)))
print(describe(Event.Tick(40)))
print(describe(Event.Pin(3)))
print(describe(Event.Fault))
```

Output:

```text
tick
big tick
pin 3
fault
```

Each arm has a pattern and a block. The pattern `Tick(n)` matches the `Tick`
variant and binds its payload to `n`. The pattern `Fault` matches the variant
with no payload.

The final `return "?"` is a fallback for the verifier's flow analysis. Every arm
returns, but the function still needs a return on the syntactic path after the
`match`. Keep such a fallback even when you believe it is unreachable; it makes
the contract explicit.

### Matching literals

`match` also works on literals:

```x
func name_of(n: i64): string {
    match n {
        0 {
            return "zero"
        }
        1 {
            return "one"
        }
        _ {
            return "many"
        }
    }
    return "?"
}

print(name_of(0), name_of(1), name_of(7))
```

Output:

```text
zero one many
```

`_` is the wildcard: it matches anything. Put it last; an earlier wildcard makes
later arms unreachable.

### Exhaustiveness

For a statically known enum, `match` must cover every variant, or include a
wildcard. This is checked.

```x
enum Light {
    Red
    Green
    Yellow
}

func action(light: Light): string {
    match light {
        Red {
            return "stop"
        }
        Green {
            return "go"
        }
        // missing Yellow
    }
    return "?"
}
```

The verifier reports a non-exhaustive match (`E0206`). Adding `Yellow` or `_`
fixes it. Exhaustiveness is valuable: when you add a variant later, every
`match` that forgot it becomes a compile error instead of a silent fallback.

### Matching nested values

Payloads can be classes or other enums. The pattern binds the payload, and you
can then use its fields or match again.

```x
class Box {
    v: i64
}

enum Item {
    Full(Box)
    Empty
}

func value(item: Item): i64 {
    match item {
        Full(b) {
            return b.v
        }
        Empty {
            return 0
        }
    }
    return -1
}

print(value(Item.Full(Box(v: 7))))
print(value(Item.Empty))
```

Output:

```text
7
0
```

The pattern `Full(b)` binds the `Box` to `b`; `b.v` reads its field.

### Matching a class field

```x
class Lamp {
    light: Light

    func action(): string {
        match self.light {
            Red {
                return "stop"
            }
            Green {
                return "go"
            }
            Yellow {
                return "caution"
            }
        }
        return "?"
    }
}

print(Lamp(light: Light.Red).action())
```

Output:

```text
stop
```

The match inspects `self.light`, which has the enum type `Light`, so the patterns
are checked against that enum.

## 0.11.5 A state machine

Enums and `match` make state machines readable.

```x
enum Traffic {
    Red
    Green
    Yellow
}

func next(state: Traffic): Traffic {
    match state {
        Red {
            return Green
        }
        Green {
            return Yellow
        }
        Yellow {
            return Red
        }
    }
    return Red
}

var state = Traffic.Red
for i in 0..4 {
    print(state)
    state = next(state)
}
```

Output:

```text
Traffic.Red
Traffic.Green
Traffic.Yellow
Traffic.Red
```

The transition function is total: every state has exactly one next state. Adding
a new state forces you to update `next`, or the compiler complains.

A payload state machine can carry progress or error details:

```x
enum Job {
    Pending
    Running(i64)
    Done(i64)
    Failed(string)
}

func report(job: Job): string {
    match job {
        Pending {
            return "waiting"
        }
        Running(percent) {
            return "running at " + str(percent) + "%"
        }
        Done(count) {
            return "done with " + str(count) + " items"
        }
        Failed(reason) {
            return "failed: " + reason
        }
    }
    return "?"
}

print(report(Job.Pending))
print(report(Job.Running(40)))
print(report(Job.Done(10)))
print(report(Job.Failed("disk full")))
```

Output:

```text
waiting
running at 40%
done with 10 items
failed: disk full
```

This is much harder to get wrong than four independent variables and a string
status.

## 0.11.6 Interfaces

An interface declares a contract: a set of method signatures that a class can
promise to provide.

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
```

`Rect` and `Square` are unrelated classes. They do not inherit from each other.
Both satisfy `Shape` because they implement `area` and `name` with the required
signatures.

An interface can be used as a parameter type or a variable type:

```x
func describe(s: Shape): string {
    return s.name() + " with area " + str(s.area())
}

val r: Shape = Rect(w: 2, h: 3)
val q: Shape = Square(side: 4)

print(describe(r))
print(describe(q))
```

Output:

```text
rect with area 6
square with area 16
```

The call `s.area()` dispatches to the concrete class at run time. The interface
guarantees that the method exists; the object supplies the implementation.

### Multiple interfaces

A class can implement more than one interface:

```x
interface Named {
    func name(): string
}

interface Sized {
    func size(): i64
}

class File from Named, Sized {
    path: string
    bytes: i64

    func name(): string = self.path
    func size(): i64 = self.bytes
}
```

The class must provide every method from every listed interface.

### Interfaces are structural

The verifier checks that the class has the required methods, with compatible
arity and return types. There is no separate “implements” table at run time in
the VM; dispatch is by method name and the object's class tag. This is an
implementation detail, but it explains why two classes can satisfy the same
interface without sharing a base class.

### What interfaces do not do

- They do not provide method bodies.
- They do not provide fields.
- They do not create inheritance.
- They do not let a class reuse another class's implementation.

For reuse, use composition: a class contains another class and calls its methods.
For a common contract, use an interface. For both, combine them.

## 0.11.7 Enums vs strings vs booleans

A boolean is enough for two states:

```x
var is_ready = true
```

An enum is better when there are three or more states, or when the states have
names that matter:

```x
enum Status {
    Pending
    Running
    Done
    Failed
}
```

A string is better when the set is open or comes from outside the program (user
input, protocol data). Then validate and convert to an enum at the boundary.

Do not use a boolean plus a string to represent four states. That is an enum
waiting to be written.

## 0.11.8 Common errors

### Non-exhaustive match

Missing a variant produces `E0206`. Add the variant or a wildcard. Prefer adding
the variant, so the compiler keeps checking completeness.

### Variant from another enum

```x
enum A {
    X
    Y
}

enum B {
    X
    Z
}

func f(a: A): i64 {
    match a {
        X { return 1 }
        Z { return 2 }     // Z belongs to B
    }
    return 0
}
```

The pattern `Z` is not a variant of `A`. Use the correct enum or qualify it if
the syntax requires it.

### Duplicate variant names

Variants must be unique within one enum. Two enums may both have a variant named
`X`; the enum type disambiguates them.

### Missing interface method

If a class says `from Shape` but does not implement `area`, verification fails.
Add the method with the exact arity and return type.

### Wrong interface signature

A method named `area` with a different parameter count or return type does not
satisfy the interface. The names match; the contract does not.

### Using an interface as a concrete class

An interface has no fields and no construction. You cannot write `Shape(...)`.
Construct a class that implements it.

### Forgetting the fallback return

A function whose `match` arms all return may still need a final `return` for the
verifier's flow analysis. Add a sensible fallback or restructure the function.

### Matching on `any`

If a value's static type is `any`, the verifier only accepts wildcard or literal
patterns, because it cannot know which enum the value belongs to. Convert or
narrow the value first, or match on a typed field.

## 0.11.9 Exercises

1. Define an enum `Direction` with `North`, `South`, `East`, `West`. Print each.
2. Write `opposite(d: Direction): Direction` with a `match`.
3. Define `Event` with `Tick(i64)`, `Message(string)` and `Stop`. Write a
   `describe` function.
4. Write a match on an integer with cases 0, 1, 2 and a wildcard.
5. Add a new variant to a matched enum and observe the exhaustiveness error.
6. Define a `Traffic` state machine and print four transitions.
7. Define `Job` with `Pending`, `Running(i64)`, `Done(i64)`, `Failed(string)`.
   Write a report function.
8. Define an interface `Shape` with `area` and `name`. Implement `Rect` and
   `Square`. Write `describe(s: Shape)`.
9. Add a `Circle` class that also implements `Shape`. Use an integer radius and
   an approximation of area without floating point, or accept an `f64` field.
10. Explain why interfaces are not inheritance.
11. Explain what `_` does in a match and why it should usually be last.
12. Convert a string status (`"pending"`, `"running"`, `"done"`) to an enum at a
    boundary, then use `match` on the enum.

## 0.11.10 What to remember

- An enum names a fixed set of variants; payload variants carry data.
- Construct variants with `Enum.Variant` or `Enum.Variant(value)`.
- `match` selects by variant, binds payloads, and checks exhaustiveness.
- `_` is a wildcard; put it last.
- Enums make invalid states hard to represent; strings do not.
- An interface is a method contract; a class satisfies it with `from`.
- Interfaces enable dispatch across unrelated classes; they are not inheritance.
- Use composition for reuse, interfaces for contracts.
- Adding a variant forces every exhaustive match to be revisited.

Next: [errors](t11-errors.md).
