# 0.10 Classes: data with behavior

A list groups values by position. A map groups values by key. A class groups
values by **meaning** and attaches operations to them. It is the main tool for
modelling a thing that has both state and behaviour: a point, an account, a
sensor, a player, a document.

This chapter explains fields, methods, `self`, construction, reference
semantics, invariants, and the design habits that keep classes small.

## 0.10.1 From loose values to a named thing

Suppose you track points on a grid. Without a class:

```x
var x1 = 3
var y1 = 4
var x2 = 10
var y2 = 12
```

It is easy to pass `x1` where `y2` was expected, or to forget one coordinate when
adding a third point. There is no name for “a point”; there are only loose
numbers.

With a class:

```x
class Point {
    x: i64
    y: i64
}

var p = Point(x: 3, y: 4)
print(p.x, p.y)
```

Output:

```text
3 4
```

Now a point is one value with two named parts. A function that takes a `Point`
cannot accidentally receive just an `x`. The shape is part of the type.

A class can also carry behaviour:

```x
class Point {
    x: i64
    y: i64

    func sum(): i64 = self.x + self.y
}

val p = Point(x: 3, y: 4)
print(p.sum())
```

Output:

```text
7
```

The method belongs to the class. It is called on an instance with `.`, and it can
read the instance's fields through `self`.

> **In plain words.** A class is a blueprint. An object (instance) is one thing
> built from that blueprint. Fields are its parts; methods are what it can do.

## 0.10.2 Declaring fields and methods

```x
class Point {
    x: i64
    y: i64

    func sum(): i64 = self.x + self.y

    func shifted(dx: i64): Point {
        return Point(x: self.x + dx, y: self.y)
    }
}
```

The class body contains:

- **fields**: `name: type`;
- **methods**: `func name(parameters): return_type { ... }` or an expression
  body.

Field names must be unique within the class. Method names must be unique too; X
does not support overloading.

Fields are read and written with dot access:

```x
var p = Point(x: 3, y: 4)
print(p.x)
p.x = 10
print(p.x, p.y)
```

Output:

```text
3
10 4
```

Reading a field does not require `var`; writing does, unless the class is
constructed in a `raw` device context (chapter 16). For ordinary objects:

```x
val p = Point(x: 3, y: 4)
print(p.x)       // fine
// p.x = 10      // error E0207: field of immutable binding
```

Use `var p` when you intend to mutate fields directly.

> **Gotcha.** `var` and `val` apply to the binding, not to every field forever.
> Another reference to the same object can still mutate it. See section 0.10.6.

## 0.10.3 Constructing an object

X does not have a separate `constructor` declaration. You construct an instance
by calling the class name with all its fields.

Named arguments are the clearest form:

```x
val p = Point(x: 3, y: 4)
```

Positional arguments follow the field declaration order:

```x
val q = Point(3, 4)
```

Both create a `Point` with `x = 3` and `y = 4`. Named arguments are better for
classes with more than two fields, because the call site says what each value
means and a field reorder cannot silently change the meaning.

Provide every field. A constructor call missing a field leaves that field without
the value you intended; the verifier and runtime are not a substitute for
supplying the full shape.

```x
// Point(x: 1)        // incomplete; do not do this
```

There are no default field values in this implementation. If you need defaults,
write a factory function or an associated method:

```x
class Point {
    x: i64
    y: i64

    func origin(): Point = Point(x: 0, y: 0)
}

val o = Point.origin()
print(o)
```

Output:

```text
{x: 0, y: 0}
```

`Point.origin()` is an **associated method**: it is called on the class name, not
on an instance. It does not use `self`. This is a convention for constructors
with defaults or for alternative ways to build an object. Use it sparingly; a
plain function `make_origin()` is equally clear.

## 0.10.4 Methods and `self`

Inside a method, `self` refers to the instance the method was called on.

```x
class Counter {
    n: i64

    func bump() {
        self.n = self.n + 1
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

`c.bump()` passes `c` as `self`. The method updates `c.n`. The method does not
take `self` as a parameter; it is implicit.

A method can call another method on the same object:

```x
class Counter {
    n: i64

    func bump() {
        self.n = self.n + 1
    }

    func bump_twice() {
        self.bump()
        self.bump()
    }

    func get(): i64 = self.n
}

var c = Counter(n: 0)
c.bump_twice()
print(c.get())
```

Output:

```text
2
```

A method can take parameters and return a value:

```x
class Counter {
    n: i64

    func add(amount: i64): i64 {
        self.n = self.n + amount
        return self.n
    }
}

var c = Counter(n: 10)
print(c.add(5))
print(c.add(-3))
```

Output:

```text
15
12
```

### Mutating methods vs returning new objects

A method can change `self`:

```x
class Account {
    owner: string
    balance: i64

    func deposit(amount: i64) {
        self.balance = self.balance + amount
    }
}
```

Or it can leave `self` alone and return a new object:

```x
class Point {
    x: i64
    y: i64

    func shifted(dx: i64): Point {
        return Point(x: self.x + dx, y: self.y)
    }
}
```

Both styles are valid. Mutation is direct and avoids allocation. Returning a new
value makes the change explicit and is easier to test. Pick one style per class
and be consistent; mixing them makes it unclear whether a call changes the
original.

A useful naming convention:

- `deposit`, `bump`, `push`, `update` suggest mutation;
- `shifted`, `with_balance`, `copy`, `sorted` suggest a new value.

## 0.10.5 Classes are references

An object lives on the heap. A variable of class type holds a reference to it.
Assignment copies the reference, not the object.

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

`a` and `b` point at the same object. Mutating through `b` is visible through
`a`.

Passing an object to a function copies the reference:

```x
func move_right(p: Point) {
    p.x = p.x + 1
}

var p = Point(x: 1, y: 2)
move_right(p)
print(p.x)
```

Output:

```text
2
```

The function changes the caller's object. If you want a copy, construct a new
one:

```x
func moved_right(p: Point): Point {
    return Point(x: p.x + 1, y: p.y)
}

val p = Point(x: 1, y: 2)
val q = moved_right(p)
print(p.x, q.x)
```

Output:

```text
1 2
```

> **Gotcha.** Two objects with equal fields are not automatically the same
> object. Two variables can also share one object. If identity matters, pass the
> object explicitly and document whether a function mutates it.

### Comparing objects

Do not compare class instances with `==` unless you have checked what equality
means for that type. Two separately constructed points with the same field
values may or may not be considered equal depending on the implementation's
value comparison. For beginner code, compare fields explicitly:

```x
if a.x == b.x && a.y == b.y {
    print("same coordinates")
}
```

This states the intended meaning and does not depend on identity.

## 0.10.6 Invariants and validation

A class often has a rule that must always hold. An account balance should not
become negative without an overdraft policy. A rectangle's width should not be
negative. A counter should not overflow silently.

Put the rule in the methods that change the object:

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

    func label(): string = self.owner + ": " + str(self.balance)
}
```

Using it:

```x
var account = Account(owner: "Ada", balance: 100)

print(account.deposit(50))       // true
print(account.withdraw(30))      // true
print(account.withdraw(500))     // false
print(account.label())           // Ada: 120
```

Output:

```text
true
true
false
Ada: 120
```

The methods return a `bool` to tell the caller whether the operation happened.
This is a simple error convention. For richer errors, `throw` an exception or
return a payload enum; chapters 0.11 and 0.12 cover those options.

### Validate at construction too

Methods cannot protect an object from a bad initial state. Validate the
arguments before constructing, or provide a factory that checks:

```x
func make_account(owner: string, initial: i64): Account {
    if initial < 0 {
        throw "initial balance cannot be negative"
    }
    return Account(owner: owner, balance: initial)
}
```

The constructor itself has no body, so it cannot reject values on its own. A
factory function is the place for construction rules.

> **Gotcha.** If a class has an invariant, every method that can break it must
> enforce it. One public field that anyone can write around the methods is enough
> to invalidate the whole design. X does not have private fields yet; discipline
> and documentation carry the load.

## 0.10.7 Classes containing collections and other classes

Fields can be lists, maps or other class types.

```x
class Inventory {
    items: list

    func add(name: string): bool {
        self.items.push(name)
        return true
    }

    func count(): i64 = self.items.len()

    func has(name: string): bool = self.items.contains(name)
}

var inv = Inventory(items: [])
inv.add("apple")
inv.add("pear")
print(inv.count(), inv.has("pear"))
```

Output:

```text
2 true
```

The list is created at construction and mutated through methods. The class owns
the list; callers interact through `add`, `count` and `has`, not by reaching into
`items` directly. This is **encapsulation** by convention: keep the representation
behind operations that preserve the invariant.

A field can be another class:

```x
class Address {
    city: string
    postcode: string
}

class Person {
    name: string
    address: Address
}

val p = Person(
    name: "Ada",
    address: Address(city: "London", postcode: "N1")
)

print(p.name, p.address.city)
```

Output:

```text
Ada London
```

The nested object is a reference. Copying `p` copies the reference to the same
address; copying the address requires constructing a new `Address`.

## 0.10.8 Printing and debugging

`print` and `str` display a class as a map of its fields:

```x
class Point {
    x: i64
    y: i64
}

val p = Point(x: 3, y: 4)
print(p)
print(str(p))
```

Output:

```text
{x: 3, y: 4}
{x: 3, y: 4}
```

This is useful for debugging, but it is not a stable serialization format. It
does not include the class name, and nested references print recursively up to a
depth limit. For a human-readable label, write a method:

```x
class Point {
    x: i64
    y: i64

    func label(): string = "(" + str(self.x) + ", " + str(self.y) + ")"
}

print(Point(x: 3, y: 4).label())
```

Output:

```text
(3, 4)
```

## 0.10.9 No inheritance; compose instead

X classes do not inherit from other classes. There is no `extends`, no
`super`, and no method overriding by subclassing. This is a deliberate design
choice: inheritance creates tight coupling and complicated dispatch.

Use **composition** instead: a class contains another class and delegates work.

```x
class Engine {
    power: i64

    func start(): string = "engine started"
}

class Car {
    name: string
    engine: Engine

    func start(): string = self.name + ": " + self.engine.start()
}

val car = Car(name: "Model X", engine: Engine(power: 300))
print(car.start())
```

Output:

```text
Model X: engine started
```

A `Car` is not an `Engine`; it has one. Composition expresses that directly.
When you need a common contract across unrelated classes, use an interface
(chapter 0.11).

## 0.10.10 Worked examples

### Point with a distance measure

There is no square-root builtin in this implementation, so use squared distance
for comparisons.

```x
class Point {
    x: i64
    y: i64

    func sum(): i64 = self.x + self.y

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

Squared distance preserves ordering: if `a` is closer than `b`, its squared
distance is smaller. It avoids floating point and a square-root operation.

### Counter with an invariant

```x
class Counter {
    n: i64

    func bump(): i64 {
        self.n = self.n + 1
        return self.n
    }

    func reset() {
        self.n = 0
    }

    func get(): i64 = self.n
}

var c = Counter(n: 0)
print(c.bump())
print(c.bump())
c.reset()
print(c.get())
```

Output:

```text
1
2
0
```

### A bank account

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

    func label(): string = self.owner + ": " + str(self.balance)
}

var acc = Account(owner: "Grace", balance: 50)
acc.deposit(25)
acc.withdraw(10)
print(acc.label())
```

Output:

```text
Grace: 65
```

### A to-do list

```x
class Task {
    title: string
    done: bool

    func label(): string {
        if self.done {
            return "[x] " + self.title
        }
        return "[ ] " + self.title
    }
}

class TodoList {
    tasks: list

    func add(title: string): bool {
        self.tasks.push(Task(title: title, done: false))
        return true
    }

    func count(): i64 = self.tasks.len()

    func print_all() {
        for task in self.tasks {
            print(task.label())
        }
    }
}

var list = TodoList(tasks: [])
list.add("learn variables")
list.add("learn loops")
list.add("learn classes")
list.print_all()
print("count:", list.count())
```

Output:

```text
[ ] learn variables
[ ] learn loops
[ ] learn classes
count: 3
```

`TodoList` owns a list of `Task` objects. `print_all` calls each task's `label`
method. The list element is dynamically a `Task`; X's method dispatch uses the
object's class tag.

## 0.10.11 Common errors

### Forgetting `self.`

```x
class Point {
    x: i64
    y: i64

    func sum(): i64 = x + y      // error: undefined names
}
```

Fields are accessed through `self`. Write `self.x + self.y`.

### Using `this` instead of `self`

`this` is not a keyword in X. The receiver is `self`.

### Wrong constructor field

```x
// Point(a: 1, b: 2)
```

The class has fields `x` and `y`, not `a` and `b`. Use the declared names.

### Missing field

```x
// Point(x: 1)
```

Supply every field. There are no default values.

### Writing a field through a `val`

```x
val p = Point(x: 1, y: 2)
// p.x = 3
```

`E0207`. Declare `var p` if you intend to mutate the object directly.

### Expecting two variables to hold independent objects

```x
var a = Point(x: 1, y: 2)
var b = a
b.x = 9
print(a.x)       // 9
```

Assignment copies the reference. Construct a new object for a copy.

### Expecting inheritance

```x
// class Dog from Animal { ... }
```

`from` is for interfaces, not class inheritance. Use composition or an interface.

### Calling a method that does not exist

```x
class Point {
    x: i64
    y: i64
}

val p = Point(x: 1, y: 2)
// p.length()
```

`E0218: class \`Point\` has no method \`length\``. Add the method or fix the name.

### Mutating a class while another part assumes it is stable

If a function stores a reference and later reads fields, another function may
have changed the object in between. Document ownership, or return copies.

## 0.10.12 Exercises

1. Write a `Point` class with `x`, `y` and a `sum` method.
2. Add a `shifted(dx)` method that returns a new point.
3. Write a `Rectangle` class with `width`, `height`, `area` and `perimeter`.
4. Write a `Counter` with `bump`, `reset` and `get`.
5. Write an `Account` with `deposit` and `withdraw` that reject invalid amounts.
6. Write an `Inventory` with a list of item names and methods `add`, `count`,
   `has`.
7. Write a `Task` and `TodoList`; print all tasks with a checkbox.
8. Explain the difference between mutating a method and returning a new object.
9. Explain why `var b = a` does not create an independent copy of a class
   instance.
10. Add a `distance_squared` method to `Point` and test it on `(0,0)` and
    `(3,4)`.
11. Write a factory function that validates an initial balance before
    constructing an `Account`.
12. Explain why two objects with equal fields can still be different objects.

## 0.10.13 What to remember

- A class groups fields and methods; an instance is one object built from it.
- Fields are declared `name: type`; methods use `func` and may use `self`.
- Construction calls the class name with named or positional fields; supply all
  fields.
- `self` is the implicit receiver; fields are accessed as `self.field`.
- Classes are references: assignment and argument passing share the object.
- `val` prevents rebinding and direct field writes; use `var` for mutation.
- Methods either mutate `self` or return a new value; choose one style.
- Put invariants in methods that can break them; validate construction with a
  factory.
- X has no inheritance; use composition and interfaces.
- `print` shows fields for debugging; write a `label` method for stable output.

Next: [enums, match and interfaces](t10-enums-match-interfaces.md).
