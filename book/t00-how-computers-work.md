# 0.1 How a computer works

This chapter assumes you have never written a program. It builds the smallest
useful mental model of a computer: what the parts are, what an instruction is,
why everything is numbers, and where your source code fits. You do not need to
memorise any of it. You need a picture you can return to when a later chapter
says “the value lives on the stack” or “the VM executes bytecode”.

## 0.1.1 A machine with no common sense

A computer is a machine that follows instructions. It has no idea what the
instructions mean. It does exactly what it is told, in the order it is told,
unless an instruction tells it to go somewhere else.

That is the whole deal. Everything impressive about computers is built from a
very small set of boring operations:

- copy a number from one place to another;
- add, subtract, multiply or compare two numbers;
- look at the result and choose the next instruction;
- move data between the machine and the outside world.

A modern processor can do billions of these per second, but it is still doing
these. A video, a chat message and a spreadsheet are long sequences of them.

> **In plain words.** A computer is an extremely fast, extremely obedient clerk
> with a very small desk, a huge filing cabinet, and no ability to guess what
> you meant.

## 0.1.2 The five parts

You can understand almost any computer by separating five parts.

| Part | Job | Everyday analogy |
|---|---|---|
| CPU | executes instructions, does arithmetic | the clerk |
| Memory (RAM) | holds the program and its data while it runs | the desk and nearby shelves |
| Storage (disk, flash) | keeps data when power is off | the filing cabinet |
| Input/output | talks to the world | eyes, hands, screen, keyboard |
| Bus | moves bytes between the parts | corridors between rooms |

The CPU is not smart. It has a handful of tiny storage slots called
**registers**, an **arithmetic logic unit** (ALU) that can add and compare, and
a circuit that can fetch the next instruction. The registers are measured in
dozens of bytes, not gigabytes. The gigabytes live in memory.

Memory is a long row of numbered boxes. Each box holds one **byte**, which is
eight **bits**. A bit is `0` or `1`. The number of a box is its **address**.
When people say “a value is at address 4096”, they mean box number 4096.

Storage is also a row of boxes, but it is much larger, much slower, and it keeps
its contents without electricity. A running program is copied from storage into
memory. That is what “loading” a program means.

## 0.1.3 Instructions

A CPU understands a small vocabulary called its **instruction set**. The exact
spelling differs between processor families, but the shape is always similar.
Here is a made-up but realistic sequence that adds two numbers:

```
LOAD   R1, 2      ; put the number 2 into register R1
LOAD   R2, 3      ; put the number 3 into register R2
ADD    R1, R2     ; R1 = R1 + R2
STORE  R1, 100    ; write R1 into memory address 100
```

A real processor might encode each line as a few bytes. The CPU repeats a cycle:

1. **Fetch** the bytes at the address in the instruction pointer.
2. **Decode** them to discover which operation they represent.
3. **Execute** the operation, possibly reading or writing registers or memory.
4. **Advance** the instruction pointer to the next instruction, unless the
   instruction was a jump.

This is called the **fetch–decode–execute** cycle. It happens constantly, even
when the computer appears idle.

The instruction pointer has other names: program counter, PC, IP. It is just a
register that says “which instruction is next”. A jump writes a new address into
it. An `if` in a high-level language eventually becomes a compare and a
conditional jump. A loop becomes a jump backwards.

### The stored-program idea

Early computers were wired for one task. The stored-program design, usually
credited to John von Neumann and his contemporaries, put the instructions in the
same memory as the data. That one idea made general-purpose computers possible:
to run a different program, you load different bytes; you do not rebuild the
machine.

It also created a security problem that still exists. If instructions and data
share memory, a bug that writes to the wrong address can overwrite instructions.
Modern systems add protection, but the underlying model is still “bytes in
memory, some of which are interpreted as instructions”.

> **Gotcha.** “The computer understands Python” is false. It understands its own
> machine instructions. A language implementation translates your text into
> those instructions, or into something another program can interpret.

## 0.1.4 Why everything is numbers

A bit has two states because two states are easy to build with electricity: on
and off. Eight bits make 256 patterns, enough to represent the numbers 0 through
255.

| Decimal | Binary | Hex |
|---|---|---|
| 0 | `0000 0000` | `00` |
| 1 | `0000 0001` | `01` |
| 2 | `0000 0010` | `02` |
| 10 | `0000 1010` | `0A` |
| 15 | `0000 1111` | `0F` |
| 16 | `0001 0000` | `10` |
| 255 | `1111 1111` | `FF` |

Binary is base 2: each position is worth a power of two. Hexadecimal is base 16:
each hex digit packs exactly four bits, so one byte is two hex digits. That is
why programmers use hex when they care about the exact bits: `0xFF` is shorter
and less error-prone than `11111111`.

If you can represent numbers, you can represent everything else by agreeing on a
mapping:

- **text**: each byte or sequence of bytes maps to a character (ASCII, UTF-8);
- **images**: numbers for red, green, blue and transparency;
- **sound**: numbers for air pressure sampled thousands of times per second;
- **instructions**: numbers that the CPU decodes as operations;
- **programs**: numbers stored as files.

An `A` in ASCII is 65. In UTF-8 it is also 65. The letter `é` is two bytes in
UTF-8. This is why “string length” can mean different things: the number of
bytes, the number of Unicode code points, or the number of visible characters.
X strings store bytes and a length. Chapter 0.5 explores the consequences.

## 0.1.5 A program is a recipe with state

A program has three ingredients:

- **input**: data from a person, a file, a network, a sensor;
- **state**: values remembered while the program runs;
- **output**: data sent back to the world.

A program that adds two numbers takes two inputs, holds them in state, computes,
and produces one output. A game takes keyboard input, keeps a world state, and
draws frames. A compiler takes source text, builds internal structures, and
writes a file.

The state is what makes programming different from a calculator. A calculator
forgets; a program can remember a name, a score, a list of customers, or the
position of every character on a screen.

## 0.1.6 Layers of translation

Humans are bad at writing long sequences of numeric instructions. So we build
layers.

```
your source code (.x)
        │  lexer: text -> tokens
        ▼
tokens
        │  parser: tokens -> tree
        ▼
syntax tree
        │  verifier: check names and types
        ▼
checked program
        │  lowering: tree -> instructions
        ▼
bytecode (.neb)
        │  virtual machine
        ▼
machine instructions executed by the CPU
```

There is also a direct path:

```
your source code (.x)
        │  compiler
        ▼
C99 source
        │  system C compiler
        ▼
machine instructions (native executable)
```

X supports both paths. The first is portable and easier to instrument. The
second produces a standalone program for a desktop or a board. Chapters 6, 7 and
8 go deeper into compilers, bytecode and virtual machines.

### Compiler, interpreter, virtual machine

A **compiler** translates a program ahead of time. The output is another program,
usually in a lower-level language or in machine code. You run the output later.

An **interpreter** reads the program and performs its operations directly. It
does not produce a separate executable.

A **virtual machine** (VM) is a program that executes a portable instruction
set. The instruction set is designed for software to execute, not for a physical
CPU. X compiles source to bytecode, then the X VM interprets that bytecode.

The boundaries are blurry. A JavaScript engine compiles to bytecode and then
compiles hot functions to machine code. X's AOT backend goes from source to C,
then uses the system C compiler. The useful question is not “is this a compiler
or an interpreter?” but “what is translated, when, and by which program?”.

> **In plain words.** A compiler is a translator who writes a new document. An
> interpreter is a translator who reads the document aloud, sentence by
> sentence. A VM is a very small machine that speaks a language designed to be
> easy to execute.

## 0.1.7 What “running a program” actually does

When you run a program, the operating system:

1. finds the executable on disk;
2. creates a **process** with its own memory;
3. copies the executable's code and initial data into memory;
4. sets up a **stack** for function calls and a **heap** for dynamically sized
   data;
5. gives the CPU an entry address;
6. waits for the program to exit or be stopped.

The stack is a region that grows and shrinks in a disciplined order. Calling a
function pushes a **frame** containing its arguments, local variables and return
address. Returning pops the frame. The heap is a less disciplined region used
for data whose size or lifetime is not known in advance.

X's VM implements its own stack and heap inside the host process. When X code
calls a function, the VM pushes a frame on the VM stack, not the C stack. That is
one reason the VM can pause a task in the middle of a call and resume it later.

You do not need these details to write your first line. You need them when
something goes wrong: a stack overflow, an out-of-memory error, a value that
changes when another function runs, or a program that works alone but fails under
concurrency.

## 0.1.8 What programming is

Programming is not typing. Typing is the smallest part. Programming is:

- **decomposition**: splitting a problem into pieces small enough to name;
- **representation**: choosing what data to keep and how to shape it;
- **precision**: saying exactly what you mean, including edge cases;
- **testing**: checking your beliefs against reality;
- **debugging**: finding the difference between what you meant and what you
  wrote.

A computer will not fill in gaps with common sense. If you forget to handle zero,
zero will happen. If you forget to stop a loop, it will run until something
kills it. This is not malice; it is obedience.

The good news is that this makes programming teachable. You can learn a small
set of patterns and combine them. Variables, conditions, loops, functions, and
collections are the alphabet. Classes and interfaces are ways to organise larger
programs. Concurrency is a way to do more than one thing at a time. None of it
requires genius; it requires patience and feedback.

## 0.1.9 Why X

X is intentionally small. It has:

- explicit types when you want them, inference when the type is obvious;
- checked integer arithmetic, so overflow becomes an error instead of silent
  nonsense;
- no truthiness: an `if` needs a real `bool`, not “something vaguely true”;
- classes without inheritance, so composition and interfaces do the organising;
- a bytecode VM, a native C99 backend, and a freestanding path for
  microcontrollers;
- diagnostics with stable error codes.

Small does not mean easy. It means there is less hidden machinery between your
intention and the machine. The rest of this part teaches the language slowly,
one construct at a time, with complete runnable examples.

## 0.1.10 A five-minute trace

Here is a tiny program. Do not worry about the syntax yet. Read it as a recipe.

```x
var total = 0
var i = 1

while i <= 3 {
    total = total + i
    i = i + 1
}

print(total)
```

Trace it with a table. Each row is the state after one loop body finishes.

| Step | `i` | `total` | Why |
|---|---|---|---|
| start | 1 | 0 | initial values |
| test `i <= 3` | 1 | 0 | true, enter body |
| body | 2 | 1 | add 1, then increment `i` |
| test | 2 | 1 | true |
| body | 3 | 3 | add 2 |
| test | 3 | 3 | true |
| body | 4 | 6 | add 3 |
| test | 4 | 6 | false, exit |

The output is `6`, because `1 + 2 + 3 = 6`. If you can trace a program by hand,
you can debug one. Tracing is the skill this book will ask you to practise more
than any other.

## 0.1.11 Exercises

1. Convert `13`, `42` and `200` to binary and hex.
2. How many different values fit in one byte? In two bytes?
3. Explain the difference between memory and storage in one sentence each.
4. What does the instruction pointer point at?
5. Why can a program overwrite its own instructions in the stored-program model?
6. Trace the program above if the condition were `i < 3` instead of `i <= 3`.
   What is the output?
7. Name one input, one piece of state and one output for a text editor.
8. Explain why “the CPU understands X” is imprecise.
9. What is the difference between a compiler and an interpreter?
10. Why does X check integer overflow instead of silently wrapping?

## 0.1.12 What to remember

- A computer executes a small instruction set very quickly and very literally.
- Memory is numbered bytes; addresses identify them; the CPU has a few registers.
- Instructions and data share memory in the stored-program model.
- Text, images, sound and instructions are all encoded as numbers.
- A compiler translates ahead of time; an interpreter executes directly; a VM
  executes a portable instruction set.
- X compiles to bytecode for the VM and can also compile to C99 for native code.
- Programming is decomposition, representation, precision, testing and
  debugging.
- Tracing values by hand is the most reliable way to understand a program.

Next: [your first program](t01-first-program.md).
