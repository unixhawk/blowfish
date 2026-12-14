# 0.2 Your first program

This chapter gets one line of X from a file to your terminal, then slows down and
explains every piece. By the end you will know how to create a file, run it,
check it, compile it to bytecode, read an error message, and change the program
without breaking it.

## 0.2.1 Before you type anything

You need the `blow` executable. In the project root, build it once:

```sh
make
```

That produces `./blow` and `./blow-runner`. You do not need to install anything
system-wide. All commands in this book assume you are in the project root and use
`./blow`.

Create a directory for experiments:

```sh
mkdir -p scratch
```

Then create a file named `scratch/hello.x`. The `.x` extension is a convention,
not magic: `blow` will happily read another name, but `.x` tells you and your
editor what the file contains.

Put exactly this in it:

```x
print("Hello, world!")
```

Save, return to the terminal, and run:

```sh
./blow run scratch/hello.x
```

You should see:

```text
Hello, world!
```

That is a complete program. It has no variables, no functions you wrote, and no
control flow. It performs one action: call a built-in function that writes text
to standard output.

> **In plain words.** A program is a list of instructions. This list has one
> instruction: “print this text”. The computer obeys it and exits.

## 0.2.2 The anatomy of one line

```x
print("Hello, world!")
```

Read it from the outside in.

- `print` is a **name**. In this case it is a built-in function provided by the
  language runtime. It is not a keyword; it is a function you can call.
- `(` starts the **argument list**. Arguments are the values you give to a
  function.
- `"Hello, world!"` is a **string literal**. The quotes are not part of the
  text. They tell the compiler where the text starts and ends.
- `)` closes the argument list.
- The line ends. X does not require a semicolon at the end of a statement.
- `print` adds a newline after its output, so the shell prompt appears on the
  next line.

The function call is also a **statement**: it is a complete action. X programs
are sequences of declarations and statements. A declaration introduces a name
(a variable, function, class, enum or interface). A statement does something
(prints, assigns, loops, returns). This program has one statement.

## 0.2.3 Several lines, several values

`print` accepts more than one value. It prints them separated by single spaces
and ends with a newline.

```x
print("Hello", "world")
print("one", 2, true, 3.5)
```

Output:

```text
Hello world
one 2 true 3.5
```

Each `print` call is its own statement. Statements run from top to bottom. There
is no implicit reordering. If you put a `print` first, it runs first.

You can also print nothing:

```x
print()
```

That writes an empty line. It is useful for spacing output.

## 0.2.4 Comments

A comment is text for humans. The compiler ignores it.

```x
// This is a single-line comment.

print("visible") // This comment starts after the statement.

/*
   This is a block comment.
   It can span several lines.
*/
print("still visible")
```

Use comments to explain **why**, not **what**. `// add one to x` above
`x = x + 1` adds nothing; `// keep the counter in range for the protocol` explains
a decision. Comments that repeat the code go stale when the code changes.

X does not have a separate “documentation comment” syntax. A comment above a
function is just a comment. The compiler does not read it.

## 0.2.5 Whitespace and line breaks

Spaces, tabs and blank lines are mostly free-form. These two programs are the
same:

```x
print("a")
print("b")
```

```x
print("a")



print("b")
```

Indentation is not significant in X. It does not use Python's indentation rules.
Braces `{` and `}` delimit blocks. You should still indent consistently: humans
read the shape of the code, and inconsistent indentation hides bugs.

Some line breaks do matter. A statement ends at a newline unless the parser can
see that the expression continues. In practice, keep one statement per line and
put opening braces on the same line as the construct:

```x
if ready {
    print("go")
}
```

That style is used throughout this book.

> **Gotcha.** A missing closing brace is not always reported on the line where
> you think it is. The parser may run to the end of the file and complain about
> an unclosed block. When you see `E0110`, look backwards for the block you
> forgot to close.

## 0.2.6 The three commands you will use most

### `blow run`

```sh
./blow run scratch/hello.x
```

Compiles the source in memory, verifies it, lowers it to bytecode, and runs it in
the VM. This is the fastest edit–run loop.

### `blow check`

```sh
./blow check scratch/hello.x
```

Parses and verifies without running. It catches syntax errors, unknown names,
arity mistakes and many type errors. It does not catch bugs that only appear with
particular values, such as an index out of bounds.

Use `check` in scripts and before committing. Use `run` while developing.

### `blow build`

```sh
./blow build scratch/hello.x scratch/hello.neb
```

Writes bytecode to a file. The `.neb` file can run without the source:

```sh
./blow-runner run scratch/hello.neb
```

`blow-runner` contains the VM and loader but not the lexer, parser or verifier.
It refuses `.x` files. This separation is useful on a small device or when you
want to prove that the program does not depend on source-level features at run
time.

There is also a native path, which you can try later:

```sh
./blow aot --exe scratch/hello.x scratch/hello
./scratch/hello
```

The AOT backend supports a subset of the language; chapter 15 explains exactly
what is supported.

## 0.2.7 What happens when you press Enter

The command `blow run` does roughly this:

1. **Read** the file as bytes.
2. **Lex** the bytes into tokens: names, strings, punctuation, numbers.
3. **Parse** the tokens into a syntax tree.
4. **Verify** the tree: are names defined? are argument counts correct? are
   types compatible? is a `val` being reassigned?
5. **Lower** the tree to bytecode instructions.
6. **Execute** the bytecode in the VM.

The output of step 6 is what you see. If step 2–4 fails, the program never runs.
That is why some mistakes are called **compile-time** errors: they are caught
before execution. Others are **runtime** errors: the program was valid, but a
particular value caused a failure while running.

Chapter 2 explains this pipeline in detail. For now, remember that there are two
different moments when things can go wrong.

## 0.2.8 Reading your first error

Programmers spend a lot of time reading errors. They are not punishment; they
are the compiler telling you where your model and the language disagree.

### Misspelled function

```x
prnt("Hello")
```

`blow check` reports something like:

```text
scratch/hello.x:1:1: error[E0202]: undefined function `prnt`
```

Read it in pieces:

- `scratch/hello.x:1:1` — file, line 1, column 1;
- `error` — severity;
- `E0202` — a stable code you can look up;
- `undefined function \`prnt\`` — what the verifier believes is wrong.

The fix is to spell `print` correctly. The compiler cannot guess that you meant
`print`, because another program might legitimately define `prnt`.

### Unterminated string

```x
print("Hello)
```

The error is `E0110: unterminated string`. The opening quote has no closing
quote before the end of the line. X strings cannot contain a raw newline; use
`\n` if you need one.

### Missing parenthesis

```x
print("Hello"
```

The parser reports `E0102`, usually “expected `)`”. The opening parenthesis was
never closed. Count parentheses from the inside out when a line gets long.

### A runtime error

```x
val xs = [1, 2, 3]
print(xs[10])
```

This passes verification: `xs` is a list, `10` is an integer, indexing is allowed.
At run time the index is outside the list. The VM stops with an index-out-of-
bounds error. The code was well-formed; the value was wrong. Chapter 0.12 shows
how to catch such errors deliberately.

> **Gotcha.** Fix the **first** error first. Later diagnostics are often
> consequences of the first one. If a missing brace confuses the parser, ten
> unrelated errors may disappear when you close it.

## 0.2.9 A program that does a little more

Change `hello.x` to:

```x
var name = "world"
var count = 3
var i = 0

while i < count {
    print("Hello,", name)
    i = i + 1
}
```

Run it. Output:

```text
Hello, world
Hello, world
Hello, world
```

You have now used a variable (`name`, `count`, `i`), a condition (`i < count`), a
loop (`while`), and assignment (`i = i + 1`). The next chapters take each of
these apart. For now, notice the shape:

```text
set up state
repeat while condition is true
    do work
    change state so the condition can eventually become false
```

Almost every program you will ever write contains this shape somewhere.

## 0.2.10 Rules of the road

- Source files are UTF-8 text.
- Statements are separated by newlines. No semicolon is required.
- Braces delimit blocks. Indent for humans, not for the compiler.
- `//` starts a line comment; `/* ... */` is a block comment.
- Names are case-sensitive: `Total` and `total` are different names.
- String literals use double quotes. Single quotes are not string delimiters in X.
- `print` is a function, not a keyword. You can shadow it in a local scope, but
  do not do that until you understand scope.
- The compiler reports errors with a file, line, column, code and message. Read
  the first one first.
- A program can be syntactically valid and still fail at run time.

## 0.2.11 Exercises

1. Print your name and the year on two separate lines.
2. Print the same sentence with `print` once, using one string, and once using
   several arguments. What is the difference in the output?
3. Add a comment above each `print` explaining what it demonstrates.
4. Introduce a typo in a function name and run `blow check`. Write down the
   error code and message.
5. Remove the closing quote from a string. What error do you get?
6. Remove a closing brace from the `while` example. What error do you get, and
   on which line is it reported?
7. Build `hello.neb` and run it with `blow-runner`. Then try to run the `.x` file
   with `blow-runner`. What happens?
8. Change `count` to `0`. How many lines are printed? Why?
9. Change `i = i + 1` to `i = i + 2` with `count = 3`. How many lines are
   printed? Trace the values.
10. Explain the difference between `blow check` and `blow run` in one sentence.

## 0.2.12 What to remember

- A program is a sequence of declarations and statements, executed top to bottom.
- `print(...)` writes values separated by spaces and a trailing newline.
- Strings are double-quoted; comments are for humans.
- `blow check` verifies; `blow run` verifies and executes; `blow build` writes
  bytecode; `blow-runner` runs bytecode without the compiler.
- Compile-time errors happen before execution; runtime errors happen with
  particular values.
- Read the first diagnostic, with its file, line, column and code.
- The basic program shape is: set up state, test a condition, do work, update
  state.

Next: [variables](t02-variables.md).
