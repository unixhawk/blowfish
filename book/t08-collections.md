# 0.9 Lists and maps: collections

A single variable holds one value. Real programs need many: a list of scores, a
set of names, a table of settings. X gives you two general-purpose collections:
the **list** (an ordered sequence) and the **map** (key → value). This chapter
covers how they store values, how to iterate them, how to change them, and the
aliasing rules that surprise almost everyone the first time.

## 0.9.1 Two shapes of data

A list is ordered and indexed by position:

```x
val names = ["Ada", "Grace", "Linus"]
```

A map is indexed by key:

```x
val ages = { ada: 36, grace: 85, linus: 54 }
```

Use a list when order matters and you access items by position. Use a map when
you look things up by name or identifier. Use a class when the fields are fixed
and the data has behaviour (chapter 0.10).

Both lists and maps are **reference values**. Assigning one to another variable
copies the reference, not the contents. That single rule explains the aliasing
examples later in this chapter.

## 0.9.2 List literals, indexing and length

```x
val xs = [10, 20, 30]

print(xs)
print(len(xs))
print(xs[0])
print(xs[2])
```

Output:

```text
[10, 20, 30]
3
10
30
```

Indices start at 0. A list of length 3 has valid indices 0, 1 and 2. Index 3 is
out of bounds.

```x
// print(xs[3])       // runtime error: index out of bounds
```

There is no negative indexing. `xs[-1]` is not “the last element”; it is an
invalid index.

You can read and write an element:

```x
var xs = [10, 20, 30]
xs[1] = 99
print(xs)
```

Output:

```text
[10, 99, 30]
```

Lists are not typed at the language level: one list can hold values of different
kinds.

```x
val mixed = [1, "two", true]
print(mixed)
```

Output:

```text
[1, two, true]
```

This is allowed, but it makes code harder to reason about. Prefer lists whose
elements have the same kind. If you need a record with named fields, use a class
or a map, not a list of unrelated values.

### `len` and `.len()`

Both forms work:

```x
val xs = [1, 2, 3]
print(len(xs))
print(xs.len())
```

Use `len(xs)` when you are treating `xs` as a generic collection; use `xs.len()`
when you are already in a method chain. They mean the same thing.

## 0.9.3 Iterating a list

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

The loop variable receives each element in order. If you need the index, keep a
counter:

```x
val names = ["Ada", "Grace", "Linus"]
var i = 0

for name in names {
    print(i, name)
    i = i + 1
}
```

Or iterate the indices:

```x
val names = ["Ada", "Grace", "Linus"]

for i in 0..names.len() {
    print(i, names[i])
}
```

The second form is useful when you need to compare an element with its
neighbours or write back into the list at the same position.

## 0.9.4 List methods

| Method | Result | Notes |
|---|---|---|
| `len()` | integer | number of elements |
| `push(v)` | bool | appends `v`, returns true |
| `pop()` | element | removes and returns the last element; empty list is an error |
| `contains(v)` | bool | equality search |
| `index_of(v)` | integer | first index, or `-1` |
| `join(sep)` | string | converts elements and joins them |
| `reverse()` | list | returns a new reversed list |
| `first()` | element | empty list is an error |
| `last()` | element | empty list is an error |

### `push` and `pop`

```x
var xs = [1, 2]
xs.push(3)
xs.push(4)
print(xs)

val last = xs.pop()
print("popped:", last)
print("now:", xs)
```

Output:

```text
[1, 2, 3, 4]
popped: 4
now: [1, 2, 3]
```

`push` grows the list. `pop` removes the last element and returns it. A list with
`push` and `pop` is a **stack**: last in, first out.

```x
var stack = []
stack.push("a")
stack.push("b")
stack.push("c")

print(stack.pop())     // c
print(stack.pop())     // b
print(stack.pop())     // a
```

Popping an empty list is an error:

```x
// [].pop()           // runtime error: pop requires a non-empty list
```

Check `len()` first if the list may be empty.

### `contains` and `index_of`

```x
val xs = [10, 20, 30]

print(xs.contains(20))
print(xs.contains(99))
print(xs.index_of(30))
print(xs.index_of(99))
```

Output:

```text
true
false
2
-1
```

`index_of` returns `-1` when the value is absent. This is a convention, not a
special value; `-1` is a valid integer elsewhere, so always check the result
before using it as an index.

### `join`

```x
val words = ["one", "two", "three"]
print(words.join(", "))
```

Output:

```text
one, two, three
```

`join` converts each element with the same display logic as `str`. It is the
inverse of `split` for string lists.

### `reverse`

```x
val xs = [1, 2, 3]
val backwards = xs.reverse()

print(xs)
print(backwards)
```

Output:

```text
[1, 2, 3]
[3, 2, 1]
```

`reverse` returns a new list; it does not mutate the original. If you want the
original variable to point at the reversed list, assign it:

```x
var xs = [1, 2, 3]
xs = xs.reverse()
print(xs)
```

### `first` and `last`

```x
val xs = [10, 20, 30]
print(xs.first())
print(xs.last())
```

Output:

```text
10
30
```

Both fail on an empty list. This is different from returning `nil`, which would
force every caller to handle two kinds of result.

## 0.9.5 Building, searching and summarising

### Sum and average

```x
val scores = [72, 85, 91]
var sum = 0

for score in scores {
    sum = sum + score
}

val average = sum as f64 / scores.len() as f64
print("sum:", sum, "average:", average)
```

Output:

```text
sum: 248 average: 82.6667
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

This assumes a non-empty list. For an empty list, `values[0]` is out of bounds.
Handle that case explicitly:

```x
val values = []

if values.len() == 0 {
    print("no values")
} else {
    var max = values[0]
    for v in values {
        if v > max {
            max = v
        }
    }
    print("max:", max)
}
```

### Building a filtered list

```x
func evens(values: list): list {
    var result = []
    for v in values {
        if v % 2 == 0 {
            result.push(v)
        }
    }
    return result
}

print(evens([1, 2, 3, 4, 5, 6]))
```

Output:

```text
[2, 4, 6]
```

The result starts empty and grows. This is the standard way to build a collection
without knowing its final size in advance.

### Searching

```x
val names = ["Ada", "Grace", "Linus"]
var found = false
var at = -1
var i = 0

for name in names {
    if name == "Grace" {
        found = true
        at = i
        break
    }
    i = i + 1
}

print("found:", found, "at:", at)
```

Output:

```text
found: true at: 1
```

The `break` stops the search once the answer is known. Without it, the loop
continues and may overwrite `at` if the value appears twice.

## 0.9.6 Nested lists

A list can contain other lists:

```x
val grid = [
    [1, 2, 3],
    [4, 5, 6],
    [7, 8, 9]
]

print(grid[1][2])       // 6
print(grid[2][0])       // 7
```

To visit every cell, nest loops:

```x
for row in grid {
    for cell in row {
        print(cell)
    }
}
```

To build a grid:

```x
var table = []
for row in 1..=3 {
    var line = []
    for col in 1..=3 {
        line.push(row * col)
    }
    table.push(line)
}
print(table)
```

Output:

```text
[[1, 2, 3], [2, 4, 6], [3, 6, 9]]
```

Nested lists are flexible but have no shape guarantee. `grid[1]` might be a
list, a number or a string at run time. If the shape is fixed, a class with
named fields is clearer.

## 0.9.7 Aliasing: two names, one list

This is the most important section for avoiding mysterious bugs.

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

`a` and `b` are not two independent lists. They are two names for the same list.
Assignment copied the reference. Mutation through either name is visible through
both.

The same happens when a list is passed to a function:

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

If you want an independent copy, build one explicitly:

```x
func copy_list(xs: list): list {
    var out = []
    for x in xs {
        out.push(x)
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

A shallow copy duplicates the outer list but not nested lists or class instances.
A deep copy duplicates everything recursively. X does not provide a generic deep
copy; write the copy you need.

> **Gotcha.** `val b = a` does not make `b` read-only or independent. It makes
> the name `b` immutable. The list itself is still mutable through `b`.

## 0.9.8 Removing elements

`pop` removes the last element. There is no general `delete` method on lists in
this implementation, so removal from the middle is explicit.

The simplest approach is to build a new list without the value:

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

This does not mutate the original and removes every occurrence. If you need to
remove by position and keep the same list object, shift the elements and pop:

```x
func remove_at(xs: list, at: i64) {
    var i = at
    while i + 1 < xs.len() {
        xs[i] = xs[i + 1]
        i = i + 1
    }
    xs.pop()
}

var xs = [10, 20, 30, 40]
remove_at(xs, 1)
print(xs)
```

Output:

```text
[10, 30, 40]
```

Check the index before calling `remove_at`. An invalid `at` can produce an
out-of-bounds write or a pop from the wrong position.

Do not remove elements from a list while a `for` loop is iterating it unless you
have thought carefully about index shifts. Building a new list is usually safer.

## 0.9.9 Map literals and access

A map associates keys with values.

```x
val ages = { ada: 36, grace: 85, linus: 54 }

print(ages["ada"])
print(ages["grace"])
print(ages)
```

Output:

```text
36
85
{ada: 36, grace: 85, linus: 54}
```

An identifier key such as `ada:` is shorthand for the string `"ada"`. These are
equivalent:

```x
val a = { ada: 36 }
val b = { "ada": 36 }
```

Keys can also be integers or other literal values:

```x
val by_id = { 1: "one", 2: "two" }
print(by_id[1])
```

Use string keys for names and integer keys for numeric identifiers. Do not mix
key types in one map unless you have a reason; `1` and `"1"` are different keys.

### Missing keys return `nil`

```x
val ages = { ada: 36 }
print(ages["bob"])
```

Output:

```text
nil
```

This makes lookup total: it always returns a value. It also means a missing key
does not fail loudly. Use `has` when absence is possible:

```x
val ages = { ada: 36 }

if ages.has("bob") {
    print("bob is", ages["bob"])
} else {
    print("no entry for bob")
}
```

### Setting and updating

```x
var ages = { ada: 36 }
ages["bob"] = 41
ages["ada"] = 37
print(ages)
```

Output:

```text
{ada: 37, bob: 41}
```

Setting a new key appends it. Updating an existing key keeps its position in the
insertion order.

### Dot access

Maps also allow field-style access for string keys:

```x
val user = { name: "Ada", score: 10 }
print(user.name)
print(user.score)
```

Output:

```text
Ada
10
```

A missing key through dot access also returns `nil`. Dot access is convenient for
record-like maps, but `user.name` and `user["name"]` mean the same thing.

## 0.9.10 Map methods

| Method | Result | Notes |
|---|---|---|
| `len()` | integer | number of visible keys |
| `has(k)` | bool | key present |
| `delete(k)` | bool | removes key; true if it existed |
| `keys()` | list | keys in insertion order |
| `values()` | list | values in insertion order |
| `clear()` | nothing | removes all visible entries |

```x
var m = { a: 1, b: 2 }

print(m.len())
print(m.has("b"))
print(m.keys())
print(m.values())

print(m.delete("a"))
print(m.has("a"))
print(m)
```

Output:

```text
2
true
[a, b]
[1, 2]
true
false
{b: 2}
```

`clear` empties the map:

```x
var m = { a: 1, b: 2 }
m.clear()
print(m)
print(m.len())
```

Output:

```text
{}
0
```

### Iterating a map

```x
val ages = { ada: 36, grace: 85, linus: 54 }

for name, age in ages {
    print(name, "is", age)
}
```

Output:

```text
ada is 36
grace is 85
linus is 54
```

The order is insertion order, not alphabetical order. If you need sorted output,
collect the keys and sort them yourself, or build a sorted list.

### Counting occurrences

This is the classic map exercise. Count how often each word appears.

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

for word, count in counts {
    print(word, count)
}
```

Output:

```text
the 3
cat 1
and 2
dog 1
bird 1
```

The `if !counts.has(word)` line initialises a new key to zero. Without it,
`counts[word] + 1` would try to add one to `nil` for the first occurrence.

### Grouping values

A map can hold lists:

```x
var by_length = {}

for word in ["a", "to", "cat", "dog", "bird"] {
    val n = word.len()
    if !by_length.has(n) {
        by_length[n] = []
    }
    by_length[n].push(word)
}

print(by_length)
```

Output:

```text
{1: [a], 2: [to], 3: [cat, dog], 4: [bird]}
```

The key is an integer length; the value is a list of words. This is a common
pattern: group items by a computed property.

## 0.9.11 Nested maps and records

Maps can contain maps:

```x
val user = {
    name: "Ada",
    address: {
        city: "London",
        postcode: "N1"
    }
}

print(user["name"])
print(user["address"]["city"])
```

Output:

```text
Ada
London
```

You can also nest through dot access:

```x
print(user.address.city)
```

Both forms return `nil` if a step is missing. `user["missing"]["city"]` is not a
safe chain: indexing `nil` is an error. Check each level or use `has`.

Maps are good for data whose keys are not known until run time, such as JSON-like
documents, counters, caches and configuration tables. Classes are better when the
fields are fixed and the operations belong to the data.

## 0.9.12 List, map or class?

| Need | Use |
|---|---|
| ordered sequence of similar items | list |
| lookup by name or identifier | map |
| fixed fields with behaviour | class |
| record with named fields but no methods | map or class |
| nested document of unknown shape | map |
| fixed layout for C or hardware | `@repr(C)` class |

A list of maps is a reasonable representation of rows:

```x
val users = [
    { name: "Ada", score: 10 },
    { name: "Grace", score: 20 }
]

for user in users {
    print(user["name"], user["score"])
}
```

A list of classes gives each row methods and a fixed shape:

```x
class User {
    name: string
    score: i64

    func label(): string = self.name + ": " + str(self.score)
}

val users = [User(name: "Ada", score: 10), User(name: "Grace", score: 20)]

for user in users {
    print(user.label())
}
```

The class version is longer but makes the shape explicit and lets operations live
next to the data. Chapter 0.10 develops that idea.

## 0.9.13 Common errors

### Index out of bounds

```x
val xs = [1, 2, 3]
print(xs[3])
```

Valid indices are 0–2. Use `xs.len() - 1` for the last element after checking
that the list is non-empty.

### Negative index

```x
print(xs[-1])
```

Not supported. Use `xs.last()` or `xs[xs.len() - 1]`.

### Popping an empty list

```x
// [].pop()
```

Runtime error. Check `len()` first.

### Assuming assignment copies

```x
val a = [1]
val b = a
b.push(2)
print(a)        // [1, 2]
```

Both names refer to the same list. Copy explicitly if needed.

### Removing while iterating

Deleting or shifting elements during a `for` loop can skip items. Build a new
list or iterate backwards with a `while`.

### Using `nil` as a number

```x
val m = {}
print(m["x"] + 1)
```

Missing keys return `nil`; `nil + 1` is an error. Check `has` or initialise the
key first.

### Assuming map order is sorted

Maps iterate in insertion order, not alphabetical or numeric order. Sort
explicitly if order matters.

### Confusing keys and values

```x
for k, v in m {
    print(k, v)
}
```

The first name is the key, the second is the value. Reversing them compiles but
produces confusing output.

### Mixing key types

`1` and `"1"` are different keys. Pick one type per map.

## 0.9.14 Exercises

1. Create a list of five names and print each on its own line.
2. Print the first, last and length of a list.
3. Write a loop that sums a list of integers.
4. Find the maximum of a non-empty list.
5. Build a list of even numbers from 1 to 20.
6. Reverse a list with the `reverse` method, then with a manual loop.
7. Explain why two names can see each other's list changes.
8. Write a function that returns a copy of a list.
9. Remove all occurrences of a value by building a new list.
10. Create a map of three names to ages. Print each entry, then delete one.
11. Count the words in `"a b a c b a"` using a map.
12. Group the words `["a", "to", "cat", "dog", "bird"]` by length.
13. Build a nested map for a user with a name and an address. Print the city.
14. Explain the difference between a list, a map and a class.
15. Fix: `for i in 0..=xs.len() { print(xs[i]) }`.

## 0.9.15 What to remember

- A list is an ordered sequence indexed from 0; a map is key → value.
- `len`, indexing, `push`, `pop`, `contains`, `index_of`, `join`, `reverse`,
  `first` and `last` are the core list tools.
- A map returns `nil` for a missing key; use `has` when absence matters.
- `keys`, `values`, `delete`, `clear` and `for k, v` are the core map tools.
- Maps iterate in insertion order, not sorted order.
- Lists and maps are references; assignment and argument passing share them.
- Build a new collection instead of mutating while iterating.
- Validate indices before reading, writing or popping.
- Choose list for order, map for lookup, class for fixed fields and behaviour.

Next: [classes](t09-classes.md).
