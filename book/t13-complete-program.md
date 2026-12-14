# 0.14 A complete program, step by step

The previous chapters introduced one construct at a time. This chapter builds a
small but complete program: a library report and lending desk. It uses variables,
numbers, strings, conditions, loops, functions, lists, maps, classes, enums,
`match`, interfaces in spirit, and exceptions. The point is not the library; it
is the process of turning requirements into a design and a design into code.

## 0.14.1 The requirements

The program must:

- hold a collection of books;
- each book has a title, an author, a genre and a number of copies;
- print a report with each book, the number of titles and the number of copies;
- count books per genre;
- lend a book by title, rejecting unknown titles and titles with zero copies;
- report failures without crashing.

No user input is required. The data is hard-coded so the program is deterministic
and easy to test. Reading input from a terminal requires an FFI or OS layer,
which chapter 20 covers.

## 0.14.2 The design

| Requirement | Construct |
|---|---|
| several books | `list` |
| fixed book fields | `class Book` |
| genre with a fixed set of values | `enum Genre` |
| choose behaviour by genre | `match` |
| count per genre | `map` |
| library operations | `class Library` |
| failure with a message | `throw` / `try` / `catch` |
| repeated output | methods and functions |

The central decision is the data model. A book is not three parallel lists; it is
one object with named fields. A library is not a loose list plus global
functions; it is an object that owns the list and exposes operations. This keeps
the representation in one place.

## 0.14.3 The full program

Create `scratch/library.x`:

```x
enum Genre {
    Fiction
    Science
    History
}

class Book {
    title: string
    author: string
    genre: Genre
    copies: i64

    func label(): string = self.title + " by " + self.author

    func genre_name(): string {
        match self.genre {
            Fiction { return "fiction" }
            Science { return "science" }
            History { return "history" }
        }
        return "unknown"
    }

    func available(): bool = self.copies > 0

    func take(): bool {
        if self.copies <= 0 {
            return false
        }
        self.copies = self.copies - 1
        return true
    }

    func give_back(): bool {
        self.copies = self.copies + 1
        return true
    }
}

class Library {
    books: list

    func add(book: Book): bool {
        self.books.push(book)
        return true
    }

    func size(): i64 = self.books.len()

    func available_copies(): i64 {
        var total = 0
        for book in self.books {
            total = total + book.copies
        }
        return total
    }

    func genre_counts(): map {
        var counts = {}
        for book in self.books {
            val g = book.genre_name()
            if !counts.has(g) {
                counts[g] = 0
            }
            counts[g] = counts[g] + 1
        }
        return counts
    }

    func report() {
        print("Library report")
        for book in self.books {
            print("-", book.label(), "genre:", book.genre_name(),
                  "copies:", book.copies)
        }
        print("titles:", self.size())
        print("copies available:", self.available_copies())
        for genre, count in self.genre_counts() {
            print("genre:", genre, count)
        }
    }
}

func borrow(lib: Library, title: string) {
    for book in lib.books {
        if book.title == title {
            if !book.take() {
                throw "no copies of " + title
            }
            print("borrowed:", title)
            return
        }
    }
    throw "not found: " + title
}

var lib = Library(books: [])

lib.add(Book(title: "Dune", author: "Frank Herbert",
             genre: Genre.Fiction, copies: 2))
lib.add(Book(title: "Cosmos", author: "Carl Sagan",
             genre: Genre.Science, copies: 1))
lib.add(Book(title: "SPQR", author: "Mary Beard",
             genre: Genre.History, copies: 0))

lib.report()

try {
    borrow(lib, "SPQR")
} catch e {
    print("error:", e)
}

try {
    borrow(lib, "Emma")
} catch e {
    print("error:", e)
}

borrow(lib, "Dune")
print("copies available after borrow:", lib.available_copies())
```

Run it:

```sh
./blow run scratch/library.x
```

Output:

```text
Library report
- Dune by Frank Herbert genre: fiction copies: 2
- Cosmos by Carl Sagan genre: science copies: 1
- SPQR by Mary Beard genre: history copies: 0
titles: 3
copies available: 3
genre: fiction 1
genre: science 1
genre: history 1
error: no copies of SPQR
error: not found: Emma
borrowed: Dune
copies available after borrow: 2
```

Read the output as a sequence of checks:

- the report shows every book and its fields;
- `titles` counts three books;
- `copies available` counts 2 + 1 + 0 = 3, not three titles;
- the genre map has one of each;
- borrowing an unavailable title fails with a message;
- borrowing an unknown title fails with a different message;
- borrowing an available title succeeds and reduces the copy count.

## 0.14.4 Building it in stages

You do not write a program this size in one burst. Build the smallest piece that
produces output, run it, then add one requirement at a time.

### Stage 1: one book

```x
enum Genre {
    Fiction
    Science
    History
}

class Book {
    title: string
    author: string
    genre: Genre
    copies: i64

    func label(): string = self.title + " by " + self.author
}

val b = Book(title: "Dune", author: "Frank Herbert",
             genre: Genre.Fiction, copies: 2)

print(b.label())
print(b.copies)
```

Output:

```text
Dune by Frank Herbert
2
```

This stage proves the data model and the constructor. Nothing else runs yet. If
this fails, do not add the library; fix the book first.

### Stage 2: a list of books

```x
var books = []
books.push(Book(title: "Dune", author: "Frank Herbert",
                genre: Genre.Fiction, copies: 2))
books.push(Book(title: "Cosmos", author: "Carl Sagan",
                genre: Genre.Science, copies: 1))

for b in books {
    print(b.label())
}
```

Output:

```text
Dune by Frank Herbert
Cosmos by Carl Sagan
```

This proves the collection and iteration before introducing a `Library` class.
It is often worth writing the loose version first and only then deciding that a
class makes the operations clearer.

### Stage 3: the library report

Move the list into `Library` and add `report`, `size` and `available_copies`.
This is the version in the full program. The output is the report block.

A useful check: `available_copies` is not `size`. Three titles can have three
copies, or zero, or a hundred. The names distinguish the two counts, and the
program prints both.

### Stage 4: lending and failure

Add `Book.take` and the `borrow` function. `borrow` has three outcomes:

- title found and a copy available: decrement, print, return;
- title found but no copies: throw `"no copies of ..."`;
- title not found: throw `"not found: ..."`.

The two `try` blocks exercise the failures. The last `borrow` succeeds.

```x
func borrow(lib: Library, title: string) {
    for book in lib.books {
        if book.title == title {
            if !book.take() {
                throw "no copies of " + title
            }
            print("borrowed:", title)
            return
        }
    }
    throw "not found: " + title
}
```

Why not return a `bool`? Either design works. The exception carries a message
that the caller prints, and it distinguishes two failure reasons. For a larger
system, a payload enum would be even more precise:

```x
enum BorrowError {
    NotFound
    NoCopies
}
```

Then the caller could `match` on the reason instead of comparing strings. Chapter
0.11 introduced payload enums; adding one here is a good exercise.

## 0.14.5 Why the structure works

### The class owns its representation

`Library` owns `books`. Callers use `add`, `report`, `size` and
`available_copies` instead of manipulating the list directly. If the
representation changes — for example, to a map keyed by title — the public
methods can stay the same.

X does not enforce private fields. A caller *can* write `lib.books` directly. The
discipline is a convention: expose operations that preserve the invariant, and
avoid reaching into another object's fields.

### The enum makes genre total

`Genre` has three variants. `Book.genre_name` matches all three and has a
fallback return. If someone adds `Poetry` later, the verifier will flag the
non-exhaustive match instead of printing `"unknown"` silently.

### The map counts without a fixed number of genres

`genre_counts` does not hard-code three counters. It uses the genre name as a
key, initialises a missing key to zero, and increments. Adding a genre requires
no change to the counting loop.

The key is a string because map keys are values; `book.genre_name()` returns a
string. An enum key would also work if maps support it in your build, but strings
keep the example simple and display well.

### The loop returns early

`borrow` searches linearly. When it finds the title, it either throws or returns.
There is no `found` flag and no post-loop branch. The early return keeps the
control flow flat.

### The failure is caught at the boundary

`borrow` throws; the top-level `try` presents the error. Lower-level code does
not decide how to print. This separation becomes important when the same
operation is called from a command line, a test and a server.

## 0.14.6 Variations to try

### Return a book

```x
func give_back(lib: Library, title: string) {
    for book in lib.books {
        if book.title == title {
            book.give_back()
            print("returned:", title)
            return
        }
    }
    throw "not found: " + title
}
```

### Search by author

```x
func find_by_author(lib: Library, author: string) {
    for book in lib.books {
        if book.author == author {
            print(book.label())
        }
    }
}
```

### List only available titles

```x
func available_titles(lib: Library) {
    for book in lib.books {
        if book.available() {
            print(book.label())
        }
    }
}
```

### Count copies per genre, not titles

The current `genre_counts` counts titles. To count copies, add `book.copies`
instead of `1`:

```x
counts[g] = counts[g] + book.copies
```

Now a genre with one title and five copies reports five. Decide which number the
report means; both are useful, but they answer different questions.

### Reject duplicate titles

`Library.add` currently accepts everything. To reject duplicates, search first:

```x
class Library {
    books: list

    func has_title(title: string): bool {
        for book in self.books {
            if book.title == title {
                return true
            }
        }
        return false
    }
}
```

If the class exposes `has_title`, `add` can throw or return `false` on a
duplicate. This is a design decision: is adding a duplicate an error, an update,
or a second copy? The code should state the answer.

## 0.14.7 Testing the program

A program is not finished when it prints something. Check the boundaries:

- a book with zero copies: `take` returns false; borrow throws;
- an unknown title: borrow throws `not found`;
- a book with one copy: borrow succeeds, then the next borrow fails;
- an empty library: report prints zero counts and no book lines;
- genre counts sum to the number of titles;
- available copies never go negative;
- returning a book increases the count by one;
- every printed line has the expected number of fields.

Write down the expected output before running. Compare line by line. When a line
differs, find the first variable whose value differs from your trace.

A simple test harness can compare the output of two runs, but the most valuable
test is a set of small cases with known answers. Chapter 18 covers the project's
test structure.

## 0.14.8 What is missing

This program is intentionally small. It does not:

- read input from a user;
- persist data to a file;
- handle dates, fines or reservations;
- authenticate users or protect data;
- support concurrent lending.

Those are real requirements for a real library, and each one needs additional
language or library support. The point here is the composition of the constructs
you have learned, not a production system.

## 0.14.9 Exercises

1. Add `give_back` and test borrowing then returning the same title.
2. Add `find_by_author` and print all books by one author.
3. Add `available_titles` and print only books with copies.
4. Change `genre_counts` to count copies instead of titles. Explain the output.
5. Add a `Poetry` genre and fix every exhaustive match.
6. Replace the two `throw` messages with a payload enum `BorrowError`.
7. Add a `has_title` method and reject duplicate titles in `add`.
8. Add a `remove(title)` method that builds a new list without the title.
9. Add a report line for the total number of copies borrowed so far.
10. Add a `Book.condition` enum (`New`, `Good`, `Worn`) and print it.
11. Write the expected output for an empty library.
12. Explain why `Library` owns the list instead of exposing it directly.

## 0.14.10 What to remember

- Start with the data model: what are the things, and what fields do they have?
- Use a class for fixed fields and behaviour, a list for many items, a map for
  lookup and counting, an enum for a fixed set of states.
- Build in stages: one object, then a collection, then operations, then failures.
- Keep invariants inside the methods that can break them.
- Use early returns to keep search and validation flat.
- Throw at the point of failure and catch at the boundary that can present it.
- Test boundaries: zero, one, missing, empty and duplicate.
- A small complete program is more instructive than a large unfinished one.

Next: [debugging](t14-debugging.md).
