# 0.5 Text: strings from the inside out

Text is everywhere: names, messages, file paths, protocol commands, error
reports. X strings are simple and strict. They are immutable byte sequences with
a length. That one sentence explains most of their behaviour, including the
surprises.

## 0.5.1 What a string actually is

At run time, an X string is:

- a sequence of bytes;
- a length;
- no terminator requirement in the language (unlike C strings);
- immutable: you cannot change a byte inside an existing string.

```x
val greeting = "hello"
print(greeting)
print(len(greeting))
```

Output:

```text
hello
5
```

The quotes are syntax, not data. `"hello"` and `"hello"` are equal strings, not
two different objects with quotes around them.

Because a string is immutable, operations that look like changes actually build
new strings:

```x
var s = "hello"
s = s + "!"
print(s)
```

The concatenation creates `"hello!"`; the variable `s` is rebound to the new
string. The original `"hello"` is unchanged and will be reclaimed when nothing
refers to it.

> **In plain words.** A string is a printed sentence on a card. You can read it,
> copy it, or write a new card with extra words, but you cannot erase a letter on
> the existing card.

## 0.5.2 Literals and escapes

A string literal starts and ends with a double quote.

```x
print("hello")
print("")              // the empty string
print("with spaces")
```

To include a quote, a newline, a tab or a backslash, use an escape sequence.

| Escape | Meaning |
|---|---|
| `\n` | newline |
| `\t` | tab |
| `\r` | carriage return |
| `\\` | backslash |
| `\"` | double quote |
| `\0` | NUL byte |
| `\xNN` | one byte with hexadecimal value `NN` |
| `\u{...}` | Unicode code point, encoded as UTF-8 |

```x
print("line one\nline two")
print("name:\tAda")
print("she said: \"hello\"")
print("backslash: \\")
print("A is \x41")
print("smile: \u{263A}")
```

Output:

```text
line one
line two
name:	Ada
she said: "hello"
backslash: \
A is A
smile: ☺
```

The `\x41` escape is a single byte `0x41`, which is the letter `A`. The `\u{263A}`
escape is a Unicode code point; X encodes it as UTF-8 bytes.

X strings do not span raw source lines. A literal cannot contain an actual
newline:

```x
// print("line one
// line two")       // error E0110: unterminated string
```

Use `\n` instead. If you want several lines, concatenate or use one literal with
embedded `\n`:

```x
val report = "name: Ada\n" + "role: engineer\n" + "status: active"
print(report)
```

> **Gotcha.** Single quotes are not string delimiters in X. `'hello'` is a
> syntax error, not a character literal and not an alternative string.

## 0.5.3 Concatenation

`+` concatenates two strings.

```x
var first = "Ada"
var last = "Lovelace"
var full = first + " " + last
print(full)
```

Output:

```text
Ada Lovelace
```

Both operands must be strings. A number is not automatically converted:

```x
// print("age: " + 36)        // runtime error
print("age: " + str(36))      // age: 36
print("age:", 36)             // age: 36, with print's separator
```

The second form is usually clearer when printing several values. The third form
avoids building an intermediate string entirely.

`str` converts primitives, strings, lists, maps and enums to a display string:

```x
print(str(42))
print(str(3.5))
print(str(true))
print(str(nil))
print(str([1, 2, 3]))
```

Output:

```text
42
3.5
true
nil
[1, 2, 3]
```

`str` is for display. It is not a serialization format and it is not guaranteed
to be parseable back into the original value.

## 0.5.4 Length is measured in bytes

`len(s)` returns the number of bytes, not the number of visible characters.

```x
print(len("abc"))        // 3
print(len("é"))          // 2, because é is two UTF-8 bytes
print(len("aé"))         // 3
```

If your text is pure ASCII, bytes and characters coincide. If it contains
accented letters, emoji, or characters from non-Latin scripts, they do not.

This matters for:

- validating a maximum field length in bytes;
- truncating text without splitting a multi-byte character;
- measuring display width (which is not the same as either bytes or code
  points);
- comparing lengths across encodings.

X does not have a separate character type. Indexing a string returns a byte
value:

```x
print("A"[0])            // 65
print("AB"[1])           // 66
print("é"[0])            // 195, the first byte of the UTF-8 encoding
print("é"[1])            // 169, the second byte
```

This is useful for byte-oriented protocols and confusing for human text. Most
beginner programs should use string methods that operate on whole substrings,
not index into strings byte by byte.

> **Gotcha.** `len("é")` is `2`, not `1`. If you write a password rule “at least
> 8 characters” using `len`, it is really “at least 8 bytes”. Decide which rule
> you mean.

## 0.5.5 Comparing strings

`==` compares the contents, not the memory addresses.

```x
val a = "hello"
val b = "hel" + "lo"

print(a == b)        // true
print(a != "world")  // true
print(a == "Hello")  // false, case matters
```

Strings are case-sensitive. `"Ada"` and `"ada"` are different.

X's string equality is exact byte equality. There is no automatic trimming,
case folding or Unicode normalisation. `"é"` written as one code point and `"e"`
followed by a combining accent may look identical but compare differently. For
beginner programs, keep input normalised or compare after `trim`/`lower` when
that is the intended rule.

## 0.5.6 The string methods

X provides a small set of methods on strings.

| Method | Result | Notes |
|---|---|---|
| `len()` | integer | number of bytes |
| `trim()` | string | removes spaces, tabs, `\r`, `\n` at both ends |
| `upper()` | string | ASCII letters only |
| `lower()` | string | ASCII letters only |
| `contains(s)` | bool | substring test |
| `starts_with(s)` | bool | prefix test |
| `ends_with(s)` | bool | suffix test |
| `split(sep)` | list | splits on a non-empty separator |

### `trim`

`trim` removes leading and trailing whitespace. It does not remove whitespace in
the middle.

```x
val raw = "  hello  "
print("[" + raw.trim() + "]")
print("[" + raw + "]")
```

Output:

```text
[hello]
[  hello  ]
```

This is the first step for almost any text input: remove accidental spaces
before comparing or validating.

### `upper` and `lower`

```x
print("BlowFish".upper())
print("BlowFish".lower())
```

Output:

```text
BLOWFISH
blowfish
```

Only ASCII letters are converted. Other alphabets are left unchanged. Do not use
`lower` as a complete case-insensitive comparison for arbitrary Unicode text.

### `contains`, `starts_with`, `ends_with`

```x
val command = "read:sensor"

print(command.contains(":"))
print(command.starts_with("read"))
print(command.ends_with("sensor"))
print(command.contains("write"))
```

Output:

```text
true
true
true
false
```

These are exact substring checks. They do not understand words, paths or
protocol grammar; they only compare bytes.

### `split`

`split(sep)` returns a list of strings. The separator must not be empty.

```x
val parts = "a,b,c".split(",")
print(parts)
print(len(parts))
print(parts[0])
print(parts[2])
```

Output:

```text
[a, b, c]
3
a
c
```

Consecutive separators produce empty strings:

```x
print("a,,b".split(","))     // [a, , b]
print(len("a,,b".split(","))) // 3
```

An empty input produces a list with one empty string:

```x
print(len("".split(",")))    // 1
```

An empty separator is an error:

```x
// print("abc".split(""))    // runtime error
```

### Joining

A list of values can be turned into a string with `join`:

```x
val words = ["one", "two", "three"]
print(words.join(", "))
print(words.join("|"))
```

Output:

```text
one, two, three
one|two|three
```

`join` converts each element with the same logic as `str`. It is the inverse of
`split` for string lists, provided the separator does not appear inside the
elements.

## 0.5.7 Building strings step by step

A common task is to accumulate a report:

```x
var report = ""
report = report + "name: Ada\n"
report = report + "role: engineer\n"
report = report + "active: true\n"
print(report)
```

This works, and for a handful of lines it is fine. Each `+` creates a new string.
For thousands of pieces, repeated concatenation can become slow because the
whole string is copied each time. X does not currently expose a string builder;
if this becomes a bottleneck, collect pieces in a list and `join` them once:

```x
val lines = ["name: Ada", "role: engineer", "active: true"]
print(lines.join("\n"))
```

The output is the same, and the list can grow without recopying the entire
report on every step.

## 0.5.8 A worked example: validating a command

```x
var command = "  READ:sensor  "
var clean = command.trim()
var upper = clean.upper()

print("raw:     [" + command + "]")
print("trimmed: [" + clean + "]")
print("upper:   [" + upper + "]")

if upper.starts_with("READ:") {
    val target = clean.split(":")[1]
    print("reading:", target)
} else {
    print("unknown command")
}
```

Output:

```text
raw:     [  READ:sensor  ]
trimmed: [READ:sensor]
upper:   [READ:SENSOR]
reading: sensor
```

Read the example as a pipeline:

1. trim accidental whitespace;
2. normalise case for the command name;
3. test the prefix;
4. split the original (already trimmed) string to preserve the target's case;
5. use index `1` for the part after the colon.

The order matters. If you split before trimming, the target may contain trailing
spaces. If you use the uppercased string for the target, `sensor` becomes
`SENSOR`, which may or may not be what the protocol wants.

> **Gotcha.** `split` returns a list. Indexing a list with `[1]` requires at
> least two elements. Validate the shape before indexing, or a malformed command
> becomes an index-out-of-bounds error.

A safer version checks first:

```x
var command = "READ:sensor"
val parts = command.split(":")

if parts.len() == 2 && parts[0].upper() == "READ" {
    print("reading:", parts[1])
} else {
    print("bad command")
}
```

Short-circuit `&&` matters here: the second condition only runs if the length is
correct. Chapter 0.6 explains why.

## 0.5.9 Common errors

### Single quotes

```x
val s = 'hello'
```

Syntax error. X uses double quotes for strings.

### Unescaped quote

```x
val s = "she said "hello""
```

The parser sees `"she said "` and then a name `hello`, then another string. Use
`\"` inside the string.

### A raw newline in a literal

```x
val s = "line one
line two"
```

`E0110: unterminated string`. Use `\n`.

### Adding a number directly

```x
print("age: " + 36)
```

Type error. Use `str(36)` or `print("age:", 36)`.

### Indexing out of bounds

```x
val s = "abc"
print(s[3])
```

Runtime error. Valid indices are `0`, `1`, `2`. The length is `3`, but the last
index is `2`.

### Empty separator

```x
"abc".split("")
```

Runtime error. There is no meaningful list of pieces when the separator is empty;
the operation would produce infinitely many splits.

### Expecting `upper` to change the original

```x
val s = "abc"
s.upper()
print(s)          // abc
```

`upper` returns a new string. It does not mutate `s`, and `s` is immutable
anyway. Use `val u = s.upper()`.

### Comparing bytes and text

```x
print("é" == "e")
```

False. They are different byte sequences. Normalise if your problem needs
accent-insensitive comparison; X does not do it automatically.

## 0.5.10 Exercises

1. Print a three-line address using one string literal with `\n`.
2. Print a sentence containing double quotes, using escapes.
3. Compute the length of your full name. Then compute the length of a name with
   an accented character. Explain the difference.
4. Trim `"  hello  "` and print it inside brackets to show the spaces are gone.
5. Convert `"MixedCase"` to upper and lower. Then try a non-ASCII letter and
   explain the result.
6. Split `"red,green,blue"` on commas. Print the list, its length and each
   element.
7. Split `"a,,b"` and explain the empty element.
8. Join `["x", "y", "z"]` with `" -> "`.
9. Validate a command: it must start with `"GET "` and contain `"/"`. Print
   `true` or `false`.
10. Build a report from a list of lines using `join("\n")`.
11. Fix this code: `print("total: " + 10)`.
12. Explain why `"abc"[3]` fails even though the string has three characters.

## 0.5.11 What to remember

- An X string is an immutable byte sequence with a length.
- Literals use double quotes; escapes cover newline, tab, quote, backslash, hex
  bytes and Unicode code points.
- `+` concatenates strings only; use `str` or `print` separators for other
  values.
- `len` counts bytes, not visible characters.
- String indexing returns a byte, not a character.
- `==` compares contents and is case-sensitive.
- `trim`, `upper`, `lower`, `contains`, `starts_with`, `ends_with` and `split`
  are the core string tools.
- `split` returns a list; validate its length before indexing.
- `join` turns a list into a string.
- Repeated concatenation is fine for small strings; collect and join for large
  ones.

Next: [conditions](t05-conditions.md).
