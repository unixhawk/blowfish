# Appendix A. Language reference

This appendix is the compact reference: grammar sketch, keywords, types,
operators, builtins, methods, annotations and error codes. It describes the
implementation in this repository, not a future specification.

## A.1 Grammar sketch

The grammar is simplified; it shows shape and precedence, not every recovery
rule.

```
program      := declaration*
declaration  := use | function | class | enum | interface | extern | native
              | val | var | const | statement
use          := "use" path ("as" IDENT)?
function     := ("pub")? "func" IDENT params ("->"? type)? body
              | ("pub")? "func" IDENT params ":" type "=" expr
params       := "(" (param ("," param)*)? ")"
param        := IDENT (":" type)?
class        := annotations "class" IDENT ("from" iface ("," iface)*)? "{"
                field* method* "}"
field        := annotations IDENT ":" type
enum         := "enum" IDENT ("{" variant* "}" | ":" type "{" variant* "}")
variant      := IDENT ("(" type ("," type)* ")")? ("=" INT)?
interface    := "interface" IDENT "{" method_sig* "}"
method_sig   := "func" IDENT params (":" type)?
extern       := "extern" "func" IDENT params (":" type)?
native       := "native" "c" "{" raw_text "}"

statement    := block | val | var | const | expr_stmt | assign | return
              | throw | if | while | for | repeat | wait | break | continue
              | match | try | raw
block        := "{" statement* "}"
if           := "if" expr block ("else" (if | block))?
while        := "while" expr block
for          := "for" IDENT ("," IDENT)? "in" expr block
repeat       := "repeat" block "until" expr
wait         := "wait" "until" expr
match        := "match" expr "{" match_arm* "}"
try          := "try" block "catch" IDENT block
raw          := "raw" block

expr         := assign_expr
assign_expr  := logic_or ("=" | "+=" | "-=" | "*=" | "/=" | "%=" | "&="
              | "|=" | "^=" | "<<=" | ">>=") assign_expr
logic_or     := logic_and ("||" logic_and)*
logic_and    := equality ("&&" equality)*
equality     := compare (("==" | "!=") compare)*
compare      := bitor (("<" | "<=" | ">" | ">=") bitor)*
bitor        := bitxor ("|" bitxor)*
bitxor       := bitand ("^" bitand)*
bitand       := shift ("&" shift)*
shift        := additive (("<<" | ">>") additive)*
additive     := multiplicative (("+" | "-") multiplicative)*
multiplicative := unary (("*" | "/" | "%") unary)*
unary        := ("-" | "!" | "~") unary | postfix
postfix      := primary (call | index | member)*
call         := "(" args? ")"
index        := "[" expr "]"
member       := "." IDENT
primary      := literal | IDENT | list | map | "(" expr ")" | lambda
literal      := INT | FLOAT | STRING | "true" | "false" | "nil"
list         := "[" (expr ("," expr)*)? "]"
map          := "{" (key ":" expr ("," key ":" expr)*)? "}"
lambda       := ("func" | "fn") params (block | ":" type "=" expr)
```

Actual parser details:

- parentheses around types;
- `..` and `..=` ranges;
- labeled arguments in calls;
- `@` annotations before classes/fields;
- `native c { ... }` scanned as raw text.

## A.2 Keywords

Declaration/control:

`use val var const func fn class interface enum extern native if else while
for in repeat until wait match try catch throw return break continue self raw`

Types and values:

`bool string list map any i8 i16 i32 i64 u8 u16 u32 u64 usize f32 f64`

Concurrency:

`spawn thread channel atom Shared`

Other:

`as true false nil`

`self` is an implicit method receiver. `func` and `fn` both introduce functions
and lambdas; `fn` is the shorter lambda spelling.

## A.3 Types

| Type | Meaning | Size (host) |
|---|---|---|
| `bool` | true/false | 1 byte |
| `i8`…`i64` | signed fixed-width integer | 1/2/4/8 |
| `u8`…`u64` | unsigned fixed-width integer | 1/2/4/8 |
| `usize` | pointer-sized unsigned | 8 |
| `f32`, `f64` | IEEE-754 float | 4/8 |
| `string` | immutable bytes + length | pointer + length |
| `list` | dynamic sequence | heap |
| `map` | insertion-ordered map | heap |
| `ptr T` | typed pointer into a grant | grant/offset/gen/kind |
| `slice T` | typed view into a grant | grant/offset/len/gen/kind |
| `channel` | bounded FIFO | runtime |
| `Shared` | mutex-protected cell | runtime |
| `atom` | atomic cell | runtime |
| `any` | dynamic value | tagged `Value` |

Classes, enums and interfaces are named types.

## A.4 Literals

- integers: decimal, `0x`, `0b`, `0o`, `_` separators;
- floats: decimal point and/or exponent;
- strings: `"..."` with escapes;
- `true`, `false`, `nil`;
- lists `[a, b]`;
- maps `{ key: value }`; identifier keys become strings;
- ranges `a..b`, `a..=b`.

## A.5 Operators and precedence

From tighter to looser:

1. postfix: `.`, `[]`, call;
2. unary: `- ! ~`;
3. `* / %`;
4. `+ -`;
5. `<< >>`;
6. `&`;
7. `^`;
8. `|`;
9. `< <= > >=`;
10. `== !=`;
11. `&&`;
12. `||`;
13. `as`;
14. assignment and compound assignment.

`&&` and `||` short-circuit. Evaluation is left-to-right. Assignment is a
statement in X, not an expression.

## A.6 Numeric semantics

- fixed-width values are range-checked on init, assignment, parameters and
  returns;
- overflow is a catchable runtime error, not wrap or undefined behaviour;
- integer division truncates toward zero; division by zero is an error;
- remainder follows the sign of the dividend;
- shifts check the shift count;
- float→int casts truncate toward zero and reject NaN/inf/out-of-range;
- int→f32 rounds to single precision;
- string `+` concatenates; `==` compares contents.

## A.7 Builtins

| Builtin | Arity | Meaning |
|---|---|---|
| `print(...)` | variadic | print values separated by spaces, newline |
| `str(v)` | 1 | convert primitive/string to string |
| `len(v)` | 1 | length of string/list/map |
| `grant(name)` | 1 | pointer to a host grant |
| `yield()` | 0 | give up the task timeslice |
| `channel(cap)` | 1 | create a buffered channel |
| `select(cases, [ms])` | 1–2 | wait on channel cases |
| `Shared(v)` | 1 | create a shared cell |
| `atom(v)` | 1 | create an atomic cell |
| `size_of(T)` | 1 | fixed layout size |
| `align_of(T)` | 1 | fixed layout alignment |
| `offset_of(T, field)` | 2 | field offset |
| `relaxed`/`acquire`/`release`/`seqcst` | 0 | atom ordering values |

## A.8 Methods by receiver

### string

`len()`, `trim()`, `upper()`, `lower()`, `contains(s)`, `starts_with(s)`,
`ends_with(s)`, `split(sep)`.

### list

`len()`, `push(v)`, `pop()`, `contains(v)`, `index_of(v)`, `join(sep)`,
`reverse()`, `first()`, `last()`.

### map

`len()`, `has(k)`, `delete(k)`, `keys()`, `values()`, `clear()`.

### ptr T

`read()`, `write(v)`, `offset(n)`, `as_slice(n)`.

### slice T

`len()`, `read(i)`, `write(i, v)`, `ptr()`.

### channel

`send(v)`, `recv()`, `close()`.

### Shared

`get()`, `set(v)`, `add(n)`, `lock(f)`.

### atom

`load(order)`, `store(v, order)`.

### thread

`join()`.

### task

`await()`.

### class

Fields and user methods. `self` is implicit. A class may satisfy interfaces.

## A.9 Annotations

| Annotation | Meaning |
|---|---|
| `@repr(C)` | C-compatible fixed layout |
| `@device` | view over a grant/address; volatile fields |
| `@volatile` | explicit volatile intent |
| `@endian(big\|little)` | byte order metadata |

Device classes require `raw` construction. Fixed layouts power `size_of`,
`offset_of`, aggregate slices and native ABI.

## A.10 Error codes (implemented)

| Code | Meaning |
|---|---|
| `E0102` | expected token/construct |
| `E0103` | statement boundary |
| `E0110` | unclosed block |
| `E0201` | undefined name |
| `E0202` | undefined function |
| `E0203` | type mismatch/cast |
| `E0204` | wrong arity |
| `E0206` | non-exhaustive/foreign match |
| `E0207` | immutable binding/field |
| `E0208` | unknown field |
| `E0209` | duplicate declaration |
| `E0210` | pointer/device access outside `raw` |
| `E0216` | value is not callable |
| `E0217` | unknown type |
| `E0218` | unknown method |
| `E0220` | break/continue outside loop |
| `E0301` | index out of bounds |
| `E0304` | integer overflow/range |
| `E0400` | lowering/AOT unsupported |
| `E0606` | closed channel (design) |
| `E0804` | wait until in a thread (design) |
| `E0902` | unresolved native symbol |
| `E0903` | native signature mismatch |

The full design table is in `SPEC.md`. Some codes are reserved for features not
implemented yet; the implementation only emits the codes above.

## A.11 AOT subset

Supported: primitives, strings, primitive/string lists, classes with
primitive/string fields and methods, simple enums, payload enums with one
primitive/string payload, interfaces with primitive/string methods, string
`try`/`catch`/`throw`, string/int/bool-keyed maps with one value type, iteration and explicit
`Map_<key>_<value>` boundary types, function values
and closures with scalar/string captures, `extern func` and `native c` FFI, atomics, threads, bounded channels, `Shared`
and synchronous tasks, `if`, `while`, range/list `for`, `repeat`,
`break`, `continue`, primitive/enum `match`, functions, recursion, `print`, `len`,
`str`, string concatenation/equality.

Rejected: non-string throws, map parameters/returns/fields, nested maps, nested closures, large/captured class/interface/list values,
tasks, pointers/slices/device classes, nested classes, interface fields, non-local interface receivers, payload enums with
class or multi-value payloads.

## A.12 What to remember

- This appendix is the quick reference; the chapters explain why.
- The implementation, tests and diagnostics are the final authority.
- A feature absent here is absent from the supported subset.
