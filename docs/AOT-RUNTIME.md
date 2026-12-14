# AOT runtime: maps, closures, concurrency, FFI and ownership

Design for the remaining C99 AOT backend work. This is a plan, not a claim
about the current implementation. The reference is the VM in `src/vm`; the AOT
backend is a subset, and every restriction below is meant to become an
`E0400` diagnostic at emit time.

- Base commit: `ebdba0e` (after AOT exceptions, slice 74).
- Design date: 2026-12-14.
- Current AOT sources: `src/aot/aot.h`, `aot.c`, `aot_expr.c`, `aot_infer.c`,
  `aot_stmt.c`, `aot_list.c`, `aot_class.c`, `aot_method.c`, `aot_enum*.c`,
  `aot_match.c`, `aot_iface*.c`, `aot_try.c`, `aot_builtin.c`.
- Current tests: `tests/aot/01-*.x` … `14-try.x`, driven by
  `tests/aot/run.sh`, which runs `blow aot` and then `cc -std=c11 -O2`.
- VM semantics used as the reference: `src/vm/vm_map.c`,
  `vm_closure.c`, `vm_task.c`, `vm_thread.c`, `vm_channel.c`,
  `vm_shared.c`, `vm_sharedval.h`, `vm_atom.c`, `vm_lock.c`, and the native
  bridge in `src/cli/native_bridge.c`.

The design deliberately does **not** add language syntax. Everything below is
one of:

1. a new C representation for a value the VM already has;
2. a compile-time restriction on an existing construct;
3. a small emitted runtime helper.

## Summary of recommendations

- Extend the existing integer tag ranges (`AotType`) and fix the unbounded
  predicates first.
- Maps are pointer handles (`AotMap *`) with insertion order, static key/value
  types, and a catchable missing-key error.
- Closures are `{ fn, env }` pairs; captures are copied by value; no `any`.
- Concurrency uses a small tagged `AotDyn` for channel/`Shared` payloads,
  real pthreads for `thread`, and deferred synchronous tasks for `spawn`.
- FFI emits exact C prototypes and embeds `native c` text in the generated
  translation unit.
- Ownership is one global arena, no per-value `free`, released at orderly
  exit; this is what makes `longjmp`-based exceptions safe.

---

## 1. The current AOT boundary and ownership model

### 1.1 One translation unit, no VM

`blow aot file.x out.c` runs the normal front end (`cli_compile`, which lexes,
parses, verifies and lowers) and calls `aot_emit`. `aot_emit` writes a single
C99 translation unit containing:

- standard includes;
- small list/string helpers;
- `setjmp`/`longjmp` exception support;
- class structs, interface tagged unions, enum tags;
- static function prototypes and definitions;
- `int main(void)` holding top-level statements.

`blow aot --exe file.x app` writes the C to a temporary file and invokes the
host `cc` through `cli_native_exe` (`src/cli/native_cc.c`). The VM, bytecode
and loader are not present.

### 1.2 The `AotType` tag model

`AotType` is a 32-bit integer with reserved ranges. The current ranges are:

| Range | Meaning | C representation |
|---|---|---|
| `0`…`9` | `AOT_INT`, `AOT_BOOL`, `AOT_FLOAT`, `AOT_STRING`, `AOT_VOID`, four list types, `AOT_BAD` | `int64_t`, `bool`, `double`, `const char *`, `void`, `AotList` |
| `1000`…`1031` | class index `i` (`AOT_CLASS_BASE + i`) | `cls<i>` |
| `2000`…`2031` | enum index `i` (`AOT_ENUM_BASE + i`) | `int64_t` or `AotEnumVal` |
| `3000`…`3015` | interface index `i` (`AOT_IFACE_BASE + i`) | `AotIfaceVal` |

All type equality is integer equality. `aot_ctype` maps a tag to the C type;
`aot_is_class`, `aot_is_enum`, `aot_is_list` etc. are range tests. This model
extends naturally to maps, closures and runtime handles by assigning more
ranges (section 2), but the existing predicates need upper bounds first:
`aot_is_iface(t)` is currently `t >= AOT_IFACE_BASE`, so any new range above
3000 would be misclassified as an interface.

### 1.3 Current value and ownership model

The boundary the task starts from is:

| Value | Emitted C | Allocation | Copy/assignment | Freed? |
|---|---|---|---|---|
| integer/width | `int64_t` | none | value | n/a |
| `bool` | `bool` | none | value | n/a |
| `f32`/`f64` | `double` (AOT collapses floats) | none | value | n/a |
| `string` literal | `const char *` to static text | static | pointer | no |
| `string` from `+`, `str(int)`, `str(float)` | `const char *` | `malloc` in `aot_concat` / `aot_str_i64` / `aot_str_f64` | pointer alias | **never** |
| `string` from `str(bool)` | static `"true"` / `"false"` | static | pointer | n/a |
| list literal | `AotList { void *data; size_t len, cap, esz; }` | `malloc` (`aot_list_lit`) | struct copy (aliases the buffer) | **never** |
| `list.push` | same `AotList` | `realloc` | mutation in place | **never** |
| class instance | `typedef struct clsN { ... } clsN;` | stack/compound literal | **by value**, all fields copied | n/a |
| simple enum | `int64_t` tag | none | value | n/a |
| payload enum | `AotEnumVal { int64_t tag; int64_t i; double f; const char *s; }` | stack/compound literal | value (string pointer aliases) | n/a |
| interface value | `AotIfaceVal { int64_t tag; union { cls0 c0; ... } u; }` | stack/compound literal | **by value**: the concrete class is copied into the union | n/a |
| exception value | `const char *` in `aot_error_value` | not copied | pointer | n/a |

Consequences that the new work must preserve or consciously change:

- **No deallocation anywhere.** There is no `free` in generated code. The
  process reclaims everything at exit.
- **Strings are immutable and NUL-terminated.** Concatenation allocates; a
  string variable is a pointer alias.
- **Lists are shallow handles**, but the current C type is a struct
  *by value*. `val b = a` copies the header, so `b.push(x)` does not update
  `a.len`/`a.cap`; this already deviates from the VM, where lists have
  reference semantics. The ownership slice (A0) fixes this by making the C
  representation `AotList *`.
- **Classes are value structs**, not VM maps. This is a documented AOT
  deviation and stays.
- **Interfaces copy a class value into the union.** Dynamic dispatch switches
  on `tag`; there is no vtable. This stays.
- **Payload enums are tagged structs** with one slot per payload kind.
- **Top-level `val`/`var` bindings are locals of `main`.** Functions cannot
  see them; the AOT backend has no module globals. Any test or design that
  needs cross-function state has to pass it explicitly (which is why the
  concurrency examples below pass `Shared`/`atom`/`channel` handles).
- **Exception state is a single global** (`static AotTryFrame *aot_try_top`,
  `static const char *aot_error_value`). It is not thread-local today. Any
  thread support must make it `_Thread_local` first.
- **Unsupported declarations are hard errors.** `aot_emit` rejects `N_USE`,
  `N_EXTERN` and `N_NATIVE` at top level. The FFI slice removes `N_EXTERN`
  and `N_NATIVE` from that rejection list.
- **`setjmp`/`longjmp` skips C cleanup.** Today that is harmless because
  nothing is freed. Once runtime objects with locks exist, each lock scope
  must have its own `setjmp` cleanup (section 5.7).

### 1.4 What is supported now

From README/book and the source:

- primitives, strings, primitive/string lists;
- classes with primitive/string fields, constructors, methods, `self`;
- simple enums and payload enums with one primitive/string payload;
- interfaces with primitive/string methods and tag-based dispatch;
- string `throw`/`try`/`catch`, nested frames, `return`/`break`/`continue`
  unwinding;
- `if`, `while`, range/list `for`, `repeat`, `break`, `continue`, `return`;
- `match` on primitives and enums;
- named functions, recursion, `print`, `len`, `str`, string concatenation and
  equality.

Not supported now: maps, closures/function values, tasks, threads, channels,
`Shared`, `atom`, `extern func`, `native c`, non-string throws, pointers,
slices, device classes, interface fields, non-local interface receivers,
class/interface casts, nested classes, lists of classes, `any`.

---

## 2. Extending `AotType` without breaking dispatch

### 2.1 New ranges

Use ranges that cannot collide with the existing ones and never rely on
"greater than" tests without an upper bound.

| Constant | Range | Meaning | C type |
|---|---|---|---|
| `AOT_DYN` | `10` | dynamic value used by channels/`Shared` | `AotDyn` |
| `AOT_MAP_BASE` | `4000`…`4047` | `map<K,V>`, encoded as below | `AotMap *` |
| `AOT_CHAN` | `4100` | `channel` (payload is dynamic) | `AotChan *` |
| `AOT_SHARED` | `4101` | `Shared` (payload is dynamic) | `AotShared *` |
| `AOT_ATOM_BASE` | `4200`…`4202` | `atom bool`/`atom i64`/`atom f64` | `AotAtom *` |
| `AOT_TASK_BASE` | `4300`…`4304` | `task T`, return-code encoded | `AotTask *` |
| `AOT_THREAD_BASE` | `4400`…`4404` | `thread T`, return-code encoded | `AotThread *` |
| `AOT_CLOSURE_BASE` | `5000`…`5063` | closure signature index | `AotClosure` |

Map encoding:

```c
/* AOT_MAP_BASE + key_code * 16 + value_code */
#define AOT_MAP_BASE 4000
#define AOT_MAP_LAST (AOT_MAP_BASE + 47)   /* 4000..4047 */

/* key codes */
#define AOT_KEY_STR  0
#define AOT_KEY_INT  1
#define AOT_KEY_BOOL 2

/* value codes: reuse the AotType-to-slot mapping */
static int aot_slot_code(AotType t); /* BOOL=0, INT=1, FLOAT=2, STRING=3,
                                        class=4, enum=5, list=6, map=7,
                                        interface=8, closure=9, dyn=10 */
```

`AotType` equality by integer still works. `map<string, i64>` is
`4000 + 0*16 + 1 = 4001`; `map<i64, string>` is `4000 + 1*16 + 3 = 4019`.

Task/thread return codes: `0 = void`, `1 = bool`, `2 = int`, `3 = float`,
`4 = string`. A task returning `i64` is `AOT_TASK_BASE + 2`.

### 2.2 Predicate and helper fixes (required first)

The following must change in `aot.h`/`aot_class.c` before any new range is
used:

```c
static bool aot_is_iface(AotType t) {
    return (int)t >= AOT_IFACE_BASE && (int)t < AOT_MAP_BASE;
}
static bool aot_is_map(AotType t) {
    return (int)t >= AOT_MAP_BASE && (int)t <= AOT_MAP_LAST;
}
static bool aot_is_chan(AotType t)    { return t == AOT_CHAN; }
static bool aot_is_shared(AotType t)  { return t == AOT_SHARED; }
static bool aot_is_atom(AotType t) {
    return (int)t >= AOT_ATOM_BASE && (int)t <= AOT_ATOM_BASE + 2;
}
static bool aot_is_task(AotType t) {
    return (int)t >= AOT_TASK_BASE && (int)t <= AOT_TASK_BASE + 4;
}
static bool aot_is_thread(AotType t) {
    return (int)t >= AOT_THREAD_BASE && (int)t <= AOT_THREAD_BASE + 4;
}
static bool aot_is_closure(AotType t) {
    return (int)t >= AOT_CLOSURE_BASE && (int)t <= AOT_CLOSURE_BASE + 63;
}
```

`aot_ctype` must gain explicit cases for every new tag (`AotDyn`, `AotMap *`,
`AotChan *`, `AotShared *`, `AotAtom *`, `AotTask *`, `AotThread *`,
`AotClosure`) and should stop using `default: return "int64_t"`; unknown tags
should be `AOT_BAD`/`"void"` plus an emitter error, because the current fallback
silently produces a wrong C type.

`aot_stmt`'s zero initializer currently emits `0` for every non-bool/float/
string type. That is invalid for struct types (`AotList`, classes,
`AotEnumVal`, `AotIfaceVal`) and must become a helper:

```c
static void aot_emit_zero(Aot *a, AotType t) {
    if (aot_is_class(t)) {
        fprintf(a->out, "((%s){0})", aot_ctype(a, t));
    } else if (t == AOT_BOOL) {
        fputs("false", a->out);
    } else if (t == AOT_FLOAT) {
        fputs("0.0", a->out);
    } else if (t == AOT_STRING || aot_is_list(t) || aot_is_map(t) ||
               aot_is_chan(t) || aot_is_shared(t) || aot_is_atom(t) ||
               aot_is_task(t) || aot_is_thread(t)) {
        fputs("NULL", a->out);
    } else if (t == AOT_DYN) {
        fputs("((AotDyn){0})", a->out);
    } else if (aot_is_closure(t)) {
        fputs("((AotClosure){0})", a->out);
    } else if (aot_is_iface(t)) {
        fputs("((AotIfaceVal){0})", a->out);
    } else if (aot_is_enum(t) && aot_is_payload_enum(a, t)) {
        fputs("((AotEnumVal){0})", a->out);
    } else {
        fputs("0", a->out);
    }
}
```

### 2.3 New tables in `Aot`

```c
#define AOT_MAX_SIG     64
#define AOT_MAX_LAMBDA  64
#define AOT_MAX_CAPTURE 8
#define AOT_MAX_EXTERN  32
#define AOT_MAX_WORKER  32

typedef struct {
    uint32_t nparams;
    AotType params[AOT_MAX_PARAM];
    AotType ret;
} AotSig;

typedef struct {
    NodeId  node;                      /* N_FUNC with name "lambda" */
    char    fname[12];                 /* lg0 */
    AotType type;                      /* AOT_CLOSURE_BASE + sig */
    uint32_t ncap;
    StrId   cap_name[AOT_MAX_CAPTURE];
    AotType cap_type[AOT_MAX_CAPTURE];
} AotLambda;

typedef struct {
    StrId    name;
    char     cname[128];               /* C symbol */
    NodeId   node;
    uint32_t nparams;
    TypeId   ptype[AOT_MAX_PARAM];     /* original TypeId for exact C width */
    AotType  pval[AOT_MAX_PARAM];
    TypeId   ret_type;
    AotType  ret;
} AotExtern;

typedef struct {
    NodeId   spawn_node;               /* N_UNARY */
    char     wname[12];                /* wk0 */
    bool     is_thread;
} AotWorker;
```

`Aot` gains `sigs`, `lambdas`, `externs`, `workers`, their counts, and a
`bool has_try; bool has_concurrency;` flag set by pre-passes. All are fixed
arrays, matching the existing bounded style (`funcs[64]`, `classes[32]`).

---

## 3. Maps

### 3.1 Surface subset

Supported in the first map slices:

```x
val ages = { ana: 30, bob: 41 }   // string keys, i64 values
ages["carl"] = 7
print(ages["ana"], len(ages), ages.has("bob"))
ages.delete("bob")
for k, v in ages { print(k, v) }
val ks = ages.keys()
```

- Map literals `{ key: value, ... }`, with identifier keys becoming strings.
- Key types: `string`, integer types (all AOT integers are `int64_t`), and
  `bool`. `f32`/`f64` keys are rejected in the first slice because exact
  float equality is a poor map key and the VM has no string fast path for
  them.
- Value types in the first slice: `bool`, integers, `f32`/`f64`, `string`.
  Later slices extend to enums, classes, lists, maps and closures because
  every AOT C type has a fixed `sizeof`; the storage copies bytes.
- Reads `m[k]`, writes `m[k] = v`, `len(m)`, `m.has(k)`, `m.delete(k)`,
  `m.keys()`, `m.values()`, `m.clear()`, and `for k, v in m`.
- Insertion order is preserved, as in the VM. Updating an existing key keeps
  its position.
- Empty literals are rejected (`E0400`), exactly like empty list literals:
  there is no syntax to name the key/value types.
- Mixed key or value types in one literal are rejected (`E0400`).

**Deliberate deviation:** the VM returns `nil` for a missing key; AOT has no
`nil` value type. First-slice `m[k]` throws the catchable string
`"map key not found"` instead. Programs that want the VM's "missing is nil"
style must test `m.has(k)`. This must be stated in the book's AOT table and in
the diagnostic help. A later slice can add a `nil`-tagged dynamic read if
needed, but that would make every map value dynamic and is not worth it now.

Dot access on maps (`m.name`, `m.extra = 9`) is not supported in the first
slice; explicit indexing is required. Map `str(...)`/`print(m)` is also
deferred because it needs a type-directed renderer.

### 3.2 C representation

A map value is a **pointer**, not a struct, so assignment aliases and mutation
is visible through every copy, matching VM reference semantics:

```c
typedef struct AotMap {
    unsigned char *data;   /* cap * (ksz + vsz) bytes, key then value */
    size_t         len, cap;
    size_t         ksz, vsz;
    uint32_t       kkind;  /* AOT_KEY_STR / _INT / _BOOL */
    uint32_t      *slots;  /* string index: 1-based entry index, 0 empty */
    size_t         hcap;
} AotMap;
```

Layout invariant: entry `i` starts at `data + i * (ksz + vsz)`; its key is the
first `ksz` bytes and its value the next `vsz` bytes. `AotMap *` is the
`AotType` representation, so `aot_ctype(map<...>)` returns `"AotMap *"`.

Emitted helpers (all `static`, emitted once):

```c
static AotMap *aot_map_new(size_t ksz, size_t vsz, uint32_t kkind);
static AotMap *aot_map_lit(size_t ksz, size_t vsz, uint32_t kkind,
                           const void *keys, const void *vals, size_t n);
static void    aot_map_put(AotMap *m, const void *k, const void *v);
static void   *aot_map_at(AotMap *m, const void *k);   /* throws if missing */
static bool    aot_map_has(const AotMap *m, const void *k);
static bool    aot_map_del(AotMap *m, const void *k);
static void    aot_map_clear(AotMap *m);
static size_t  aot_map_len(const AotMap *m);
static const void *aot_map_key_at(const AotMap *m, size_t i);
static const void *aot_map_val_at(const AotMap *m, size_t i);
static AotList *aot_map_keys(const AotMap *m);
static AotList *aot_map_values(const AotMap *m);
```

Implementation rules:

- `aot_map_new` allocates the header from the arena and starts `data == NULL`,
  `cap == 0`, `hcap == 0`.
- Growth doubles `cap`, allocates a new `data` block, copies, and abandons the
  old block (arena; no `realloc` copy is required if the arena offers a
  size-class-preserving realloc, but the design assumes copy).
- String keys use an open-addressed FNV-1a index sized to at least `2 * len`,
  power of two. Integer and bool keys use a linear scan, like
  `vm_map_get`'s non-string path.
- `aot_map_put` updates an existing key in place, otherwise appends. It
  rebuilds the string index when it grows past the load factor.
- `aot_map_del` `memmove`s the tail and rebuilds the string index.
- Key equality: `strcmp` for strings, `memcmp` for bool/int. String keys are
  borrowed pointers; strings are immutable and arena-owned, so no copy is
  required, but the map must not outlive the arena (it cannot).
- `aot_map_at` throws `"map key not found"` through `aot_throw`; it therefore
  needs a forward declaration of `aot_throw` before the helper block (or the
  try support must be emitted first).
- `aot_map_keys`/`aot_map_values` build an `AotList *` with `esz = ksz`/`vsz`
  and copy bytes. They are only legal when the element type is a list element
  type supported by the current list subset; otherwise the emitter reports
  `E0400`.

### 3.3 Lowering

Literal (`N_MAP`) in `aot_expr.c`:

```c
fputs("aot_map_lit(sizeof(", out);
emit key ctype;
fputs("), sizeof(", out);
emit value ctype;
fprintf(out, "), %s, (", kkind_name);
/* key array compound literal */
emit each key expression, comma separated;
fputs("), (", out);
emit each value expression;
fprintf(out, "), %u)", count);
```

For `{ ana: 30, bob: 41 }`:

```c
aot_map_lit(sizeof(const char *), sizeof(int64_t), AOT_KEY_STR,
            (const char *[]){"ana", "bob"}, (int64_t[]){30, 41}, 2)
```

Read `m[k]`:

```c
(*(int64_t *)aot_map_at(m, &(const char *){"ana"}))
```

The compound literal address gives a one-shot temporary, so every key
expression is evaluated exactly once, left-to-right.

Write `m[k] = v` (only when `m` is a local map pointer, mirroring the existing
local-only list/index restrictions of first slices):

```c
{ const char *mk = <key>; int64_t mv = <value>; aot_map_put(m, &mk, &mv); }
```

`for k, v in m` extends `aot_for` (currently rejects `has_second`) with:

```c
for (size_t i0 = 0; i0 < m->len; i0++) {
    K k = *(K *)aot_map_key_at(m, i0);
    V v = *(V *)aot_map_val_at(m, i0);
    ...
}
```

Method calls are handled before class/interface dispatch:

```c
bool aot_map_method_call(Aot *a, AstNode *call, AotType *type, bool *handled);
```

- `len(m)` is also handled by `aot_builtin_call`: infer the argument; if it is
  a map, emit `((int64_t)aot_map_len(m))`.
- `has`, `delete`, `clear`, `keys`, `values` are member calls, so they do not
  collide with user functions.
- `delete`/`clear` require a local map pointer (or an emitted temp) because
  they mutate the header.
- `keys()` returns `list<K>` only when `K` is `bool`/integer/string;
  `values()` returns `list<V>` only when `V` is a supported list element.
  Otherwise `E0400`.

### 3.4 Integration points

| File | Change |
|---|---|
| `aot.h` | map ranges, `AotMap`, helper prototypes, `aot_map_of/key/val`, `aot_map_method_call`, `aot_map_index` |
| `aot.c` | emit the map helper block; optionally emit map typedefs in the runtime section |
| `aot_class.c` | `aot_ctype` for map; `aot_is_map`; predicate upper bounds |
| `aot_infer.c` | `N_MAP`; `N_INDEX` on maps; map member calls; `len` |
| `aot_expr.c` | `N_MAP`; `N_INDEX` map path; map method dispatch |
| `aot_stmt.c` | map index assignment; zero initializer for map locals |
| `aot_builtin.c` | `len(map)` |
| `aot_loop.c` | two-binding `for` over a map |
| `aot_list.c` | no logic change if lists move to pointers in A0; `keys/values` build lists |
| `Makefile` | add `src/aot/aot_map.c` |
| new `aot_map.c` | literal/method/index lowering and the map runtime emitter |

### 3.5 Acceptance tests

`tests/aot/17-map.x`:

```x
val ages = { ana: 30, bob: 41 }
print(len(ages), ages["ana"], ages["bob"])
ages["carl"] = 7
print(len(ages), ages["carl"], ages.has("ana"), ages.has("zoe"))
ages.delete("bob")
print(len(ages), ages.has("bob"))
var total = 0
for k, v in ages {
    total = total + v
}
print("total:", total)
val ks = ages.keys()
print(len(ks), ks[0], ks[1])
```

`17-map.expected`:

```text
2 30 41
3 7 true false
2 false
total: 37
2 ana carl
```

`tests/aot/18-map-keys.x`:

```x
val by_id = { 1: "one", 2: "two" }
print(by_id[1], by_id[2], len(by_id))
by_id[3] = "three"
print(by_id[3], len(by_id))
val flags = { true: 10, false: 20 }
print(flags[true], flags[false])
try {
    print(by_id[99])
} catch e {
    print("missing:", e)
}
```

`18-map-keys.expected`:

```text
one two 2
three 3
10 20
missing: map key not found
```

---

## 4. Closures

### 4.1 Surface subset

The VM has first-class closures: captures are copied by value, assigning to a
captured local is rejected, and a closure cannot capture across more than one
lexical level (`lower_closure.c`). AOT supports the same, with these
additional restrictions:

- The lambda return type is the annotated type, or `void` when the annotation
  is omitted, exactly like AOT functions. A non-void lambda must annotate its
  return type; the AOT backend does not infer it. `func(x: i64): i64 { ... }`
  is an `i64` callback, `func(x: i64) { ... }` is a `void` callback (used by
  `Shared.lock` to keep the old value).
- `any` is not an AOT type. A lambda value can be bound to a local with
  `val f = func(...)`, passed to a parameter whose type is a compatible
  closure, and called; `func make(...): any` and `f: any` are `E0400` in the
  first closure slice. A later slice can resolve an `any` that is always the
  same closure signature.
- Captures: at most 8; only locals of the immediately enclosing function;
  `self` capture is rejected until classes have reference semantics;
  captured strings/lists/maps are copied as handles (pointer alias), captured
  primitives by value. That matches VM `Value` capture. Captured class values
  are copied by value, following AOT's class deviation rather than the VM's
  reference semantics; document this next to the class restriction.
- Named functions can be used as values (`val g = twice`), as in the VM.
- No closures cross threads (the VM says the same); `thread`/`spawn`
  parameters reject closure types in the first slice.
- Closure fields in classes and closure payloads in enums are rejected in the
  first slice.

### 4.2 Type encoding

A closure type is an interned signature:

```c
typedef struct {
    uint32_t nparams;
    AotType params[AOT_MAX_PARAM];     /* primitive/string/list/map/class/... */
    AotType ret;                       /* may be AOT_VOID */
} AotSig;
```

`AotType` for a closure is `AOT_CLOSURE_BASE + index_into_sigs`. All closure
types share one C representation, so the C name can be a single
`AotClosure`; the tag still enforces arity and parameter/return types in
`aot_infer`/`aot_expr`.

### 4.3 C representation

```c
typedef struct AotClosure {
    void (*fn)(void);
    void *env;
} AotClosure;
```

The function pointer is created by casting the generated function to
`void (*)(void)` and cast back to its exact prototype at the call site. This is
a deliberate, contained representation choice: every emitted call casts back
to the type it was created from, and AOT's `AotType` has already checked the
signature. It avoids per-signature typedef ordering problems. If a future
reviewer prefers strict ISO C, replace it with per-signature typedefs plus a
signature pre-pass; the rest of the design is unchanged.

Per signature, emit a call helper when the signature is interned:

```c
static int64_t aot_call_s0(AotClosure f, int64_t a0) {
    return ((int64_t (*)(void *, int64_t))f.fn)(f.env, a0);
}
static void aot_call_s1(AotClosure f, const char *a0) {
    ((void (*)(void *, const char *))f.fn)(f.env, a0);
}
```

Creation of a lambda with one capture:

```c
typedef struct { int64_t c0; } AotEnv_lg0;

static int64_t aot_lg0(void *envp, int64_t x) {
    AotEnv_lg0 *env = (AotEnv_lg0 *)envp;
    return x + env->c0;
}
```

At the definition site, emit a compound literal plus an environment helper:

```c
static AotClosure aot_env_lg0(int64_t c0) {
    AotEnv_lg0 *e = (AotEnv_lg0 *)aot_alloc(sizeof *e);
    e->c0 = c0;
    return (AotClosure){ (void (*)(void))aot_lg0, e };
}
```

Call site:

```c
aot_call_s0(add, 7)
```

This works for locals, named functions and arbitrary callee expressions, so
`func(x: i64): i64 { return x * 2 }(21)` is supported without a statement
temporary.

### 4.4 Capture discovery and emission order

The emitter writes directly to `a->out`, so lambda bodies cannot be emitted
inline. The plan:

1. **Pre-pass `aot_collect_sigs` / `aot_collect_lambdas`.** Before emitting
   any body:
   - intern a signature for every top-level function, so a named function used
     as a value (`val g = twice`) never discovers a new signature after the
     call helpers have been emitted;
   - walk `ast->nodes` for `N_FUNC` nodes whose `name` is the parser's
     `"lambda"` string; intern each lambda signature from parameter types and
     the annotated return type (or `AOT_VOID` when omitted), assign an
     `AotLambda` id (`lg0`), and emit a prototype:
     ```c
     static int64_t aot_lg0(void *env, int64_t x);
     ```
   - emit one `aot_call_sN` helper for every interned signature
     (`AOT_MAX_SIG` is 64, so this stays bounded).
   - a signature with an unsupported parameter/return type must not be
     interned; report the existing `E0400` and stop, rather than emitting a
     helper with `AOT_BAD` in it.
2. **At the definition site** (`aot_expr` case `N_FUNC`):
   - Save the current symbol stack; install a fresh one seeded with the lambda
     parameters.
   - Emit the body into a scratch buffer (`open_memstream`, or a growable
     string file). `aot_expr`'s `N_IDENT` fallback checks the lambda's locals;
     if absent, checks the saved enclosing symbol stack and records a capture
     (`cap_name`, `cap_type`) then emits `env->cN`. If absent there too, checks
     named functions, order constants, then errors.
   - Restore the symbol stack. Emit `aot_env_lgN(...)` with the captured
     expressions from the enclosing scope, producing an `AotClosure`.
   - Append the buffered body to a queue of function definitions.
3. **After all top-level functions/methods**, emit queued lambda bodies in
   order. Nested lambdas discovered while emitting a body append more queue
   entries; the loop runs until the queue is empty. The verifier already
   rejects captures deeper than one level, so this terminates with small
   depth.

Environment layout is declaration order of captures; each capture is copied
at creation time, so later writes to the enclosing variable are invisible to
the closure (VM semantics).

Named function value (`N_IDENT` fallback in `aot_expr`):

```c
if ((fi = aot_find_func(a, name)) >= 0) {
    /* intern signature from funcs[fi] parameters and fret */
    fprintf(out, "((AotClosure){ (void (*)(void))%s, NULL })", a->fname[fi]);
}
```

### 4.5 Call lowering

`aot_expr` case `N_CALL` keeps direct named calls direct. The callee is
resolved in this order:

1. a local binding with a closure type -> closure call;
2. an `N_IDENT` that resolves to a top-level function -> direct `fnN(...)`
   (the existing path);
3. an arbitrary expression with a closure type -> closure call.

Only case 1 and case 3 use the helper:

```c
AotType ct = aot_infer(a, n->as.call.callee, &ok);
if (aot_is_closure(ct) && !direct_function_callee(n)) {
    AotSig *sig = aot_sig(a, ct);
    /* check callee arity == sig->nparams */
    fprintf(out, "aot_call_s%u(", (unsigned)(sig - a->sigs));
    emit callee;
    for each arg: emit ", "; aot_expr_as(arg, sig->params[i], &at);
    fputc(')', out);
    *type = sig->ret;
    return true;
}
```

`direct_function_callee` is true only for an `N_IDENT` with no local binding
whose name matches `aot_find_func`. This preserves direct calls while still
allowing a local closure to shadow a function name.

`aot_infer` mirrors this: `N_CALL` returns `fret[fi]` for a direct named
function, `sig->ret` for a closure callee; `N_FUNC` returns its interned
closure type; `N_IDENT` returns a named function's closure type only when it
is used as a value (not as the callee of a direct call).

### 4.6 Integration points

| File | Change |
|---|---|
| `aot.h` | closure range, `AotSig`, `AotLambda`, `aot_sig`, `aot_lambda`, `aot_closure_call` |
| `aot.c` | `aot_collect_sigs`/`aot_collect_lambdas` before the runtime block; emit lambda prototypes after function prototypes; emit queued bodies after methods/interfaces |
| `aot_class.c` | `aot_ctype` -> `"AotClosure"`; `aot_is_closure` |
| `aot_expr.c` | `N_FUNC`; `N_IDENT` named-function fallback; `N_CALL` closure branch |
| `aot_infer.c` | `N_FUNC`; `N_IDENT` fallback; `N_CALL` closure branch |
| `aot_stmt.c` | zero initializer for closure locals |
| new `aot_closure.c` | signature interning, env helpers, call helpers, body queue |
| `Makefile` | add `src/aot/aot_closure.c` |

### 4.7 Tests

`tests/aot/19-closure.x`:

```x
func run(offset: i64): i64 {
    val add = func(x: i64): i64 { return x + offset }
    return add(7)
}
func twice(x: i64): i64 = x * 2

print(run(10))
val f = func(x: i64): i64 = x + 1
print(f(41))
val g = twice
print(g(21))
```

Expected:

```text
17
42
42
```

`tests/aot/20-closure-capture.x`:

```x
func make(): i64 {
    val xs = [10, 20, 30]
    val pick = func(i: i64): i64 { return xs[i] }
    return pick(1)
}
func shadow(x: i64): i64 {
    var y = x
    val f = func(z: i64): i64 { return y + z }
    y = 100
    return f(1)
}
print(make())
print(shadow(5))
```

Expected:

```text
20
6
```

The second test pins by-value capture: `y` is 5 when the closure is created,
even though the enclosing function later assigns 100.

---

## 5. Concurrency

### 5.1 Runtime organization

The generated program uses:

- **one process-global arena** for all script values (section 7), with a
  mutex when concurrency is present;
- **thread-local exception state**:
  ```c
  static _Thread_local AotTryFrame *aot_try_top;
  static _Thread_local const char *aot_error_value;
  ```
  `_Thread_local` is C11, already the AOT target (`-std=c11`).
- **pthreads** only for `thread`; tasks are synchronous and need no thread.
- **`stdatomic.h`** for `atom`; no other synchronization for atoms.
- `#include <pthread.h>` and the arena mutex are emitted only when the module
  uses `spawn`, `thread`, `channel`, `Shared` or `atom` (`AOT_CONCURRENCY`).
  `blow aot --exe` links `-pthread` in that case.

`aot_type` additions: the base type names `channel` and `Shared` map to
`AOT_CHAN`/`AOT_SHARED`; `N_TYPE_ATOM` maps to `AOT_ATOM_BASE + kind`. A bare
`task`/`thread` annotation (without a return type) is `E0400` in the first
slice; `spawn`/`thread` expressions get their task/thread type from the called
function's return type instead.

`aot_expr`/`aot_infer` recognize the `N_IDENT` callees `channel`, `Shared` and
`atom` before the named-function fallback, plus the order identifiers
`relaxed`/`acquire`/`release`/`seqcst`/`acqrel`. `N_UNARY` gains `spawn` and
`thread` cases before the arithmetic unary cases. Member calls on a
concurrency handle (`send`/`recv`/`close`, `get`/`set`/`add`/`lock`,
`load`/`store`, `await`/`join`) go through a new
`aot_conc_method_call`/`aot_conc_method_ret` pair placed before the existing
class/interface dispatch.

### 5.2 The dynamic value: `AotDyn`

`channel` and `Shared` are untyped in X (`channel`, `Shared`), and the VM
stores dynamic `Value`s in them. AOT uses a small tagged union for exactly the
values those boundaries accept:

```c
typedef enum {
    AOT_DYN_NIL = 0, AOT_DYN_BOOL, AOT_DYN_INT, AOT_DYN_FLOAT, AOT_DYN_STR,
    AOT_DYN_CHAN, AOT_DYN_SHARED, AOT_DYN_ATOM, AOT_DYN_TASK, AOT_DYN_THREAD
} AotDynTag;

typedef struct {
    uint32_t tag;
    union {
        bool        b;
        int64_t     i;
        double      f;
        const char *s;
        AotChan    *chan;
        AotShared  *shared;
        AotAtom    *atom;
        AotTask    *task;
        AotThread  *thread;
    } as;
} AotDyn;
```

`AotDyn` is a value type: copies are cheap and strings are immutable
pointers into the arena. It is **not** a general `any`: it is only the payload
of channels/`Shared`, thread/task arguments/results, and the result of
`recv`/`get`/`load`-style reads. Static AOT types still drive local variables,
arithmetic and function signatures.

Boxing/unboxing helpers:

```c
/* boxing: concrete -> AotDyn */
static AotDyn aot_box_nil(void);
static AotDyn aot_box_bool(bool v);
static AotDyn aot_box_int(int64_t v);
static AotDyn aot_box_float(double v);
static AotDyn aot_box_str(const char *v);
static AotDyn aot_box_chan(AotChan *v);
static AotDyn aot_box_shared(AotShared *v);
static AotDyn aot_box_atom(AotAtom *v);

/* unboxing: AotDyn -> concrete, throws on tag mismatch */
static int64_t     aot_dyn_int(AotDyn v);
static bool        aot_dyn_bool(AotDyn v);
static double      aot_dyn_float(AotDyn v);
static const char *aot_dyn_str(AotDyn v);
static AotChan    *aot_dyn_chan(AotDyn v);
static AotShared  *aot_dyn_shared(AotDyn v);
static AotAtom    *aot_dyn_atom(AotDyn v);

static void        aot_dyn_print(AotDyn v); /* nil/bool/int/float/string */
```

`aot_expr_as` is the single coercion point:

- `want` concrete and `have == AOT_DYN`: unbox with `aot_dyn_*`;
- `want == AOT_DYN` and `have` concrete: box with `aot_box_*` (including
  handles, so a `channel`/`Shared`/`atom` can be passed to a thread);
- everything else keeps the existing class/interface logic.

`aot_infer` and `aot_expr` for binary operators follow these rules:

- if exactly one operand is `AOT_DYN` and the other is concrete
  `int`/`float`/`bool`/`string`, the result uses the concrete type and the
  dynamic operand is unboxed;
- if both are `AOT_DYN`, the expression is `E0400` ("dynamic + dynamic needs a
  static type"); the user can annotate a local (`var x: i64 = ...`);
- comparisons return `bool` after unboxing;
- `print(dyn)` uses `aot_dyn_print`; `str(dyn)` uses a `aot_dyn_to_str`
  helper; `len(dyn)` unboxes to `string` at runtime and throws if the tag is
  not string.

The binary codegen path is:

```c
static bool aot_dynamic_binary(Aot *a, AstNode *n, AotType l, AotType r,
                               AotType *out) {
    if (l == AOT_DYN && r == AOT_DYN) {
        aot_error(a, n->span, "dynamic operand needs a static type");
        return false;
    }
    AotType t = (l == AOT_DYN) ? r : l;   /* int/float/bool/string */
    fputc('(', a->out);
    if (!aot_expr_as(a, n->as.binary.lhs, t, &l)) return false;
    fputs(bin_op((TokenKind)n->as.binary.op), a->out);
    if (!aot_expr_as(a, n->as.binary.rhs, t, &r)) return false;
    fputc(')', a->out);
    *out = bin_bool((TokenKind)n->as.binary.op) ? AOT_BOOL : t;
    return true;
}
```

String `+` uses `aot_concat` after unboxing both sides to `string`; string
`==`/`!=` uses `strcmp`, as the existing path does.

This is the same dynamic behavior the VM has at these boundaries, with
runtime checks instead of silent coercion.

### 5.3 Atoms

The VM supports `bool`, `int64_t` and `double` atoms (`vm_atom.c`), with
`load`/`store` and `relaxed`, `acquire`, `release`, `seqcst`; `acqrel` is
rejected for both.

AOT type: `atom T` from `N_TYPE_ATOM` (`aot_type` currently returns
`AOT_BAD` for it) or inferred from `atom(init)`:

- `atom true` / `atom bool` -> `AOT_ATOM_BASE + 0`;
- `atom 0` / `atom i64` (any integer width) -> `AOT_ATOM_BASE + 1`;
- `atom 1.5` / `atom f64` -> `AOT_ATOM_BASE + 2`.

C representation:

```c
typedef struct {
    _Atomic(uint64_t) bits;
    uint32_t          kind;   /* 0 bool, 1 int, 2 float */
} AotAtom;
```

Floats are stored as their bit pattern, exactly like `vm_atom.c`. Helpers:

```c
static AotAtom *aot_atom_new_int(int64_t v);
static AotAtom *aot_atom_new_bool(bool v);
static AotAtom *aot_atom_new_float(double v);
static int64_t  aot_atom_load_int(AotAtom *a, int order);
static bool     aot_atom_load_bool(AotAtom *a, int order);
static double   aot_atom_load_float(AotAtom *a, int order);
static void     aot_atom_store_int(AotAtom *a, int64_t v, int order);
static void     aot_atom_store_bool(AotAtom *a, bool v, int order);
static void     aot_atom_store_float(AotAtom *a, double v, int order);
```

The order argument is an integer expression. `relaxed`, `acquire`, `release`,
`seqcst` resolve as constants in `aot_expr`'s `N_IDENT` path (they are plain
identifiers in the lexer). `acqrel` is emitted as 3, and the runtime
`aot_order_load`/`aot_order_store` helpers throw `"invalid memory order"`,
mirroring the VM's runtime rejection. Type checking: `store`'s value type must
equal the atom's inner type; `load` returns the inner type.

### 5.4 Threads

`thread f(args)` is an `N_UNARY` whose operand is an `N_CALL` to a named
function (the VM lowering has the same rule). AOT collects these in an
`AotWorker` pre-pass keyed by the `N_UNARY` node and emits one wrapper plus
prototype per target function:

```c
typedef AotDyn (*AotWorkerFn)(AotDyn *args, uint32_t argc);

typedef struct AotThread {
    pthread_t          tid;
    AotWorkerFn        fn;
    AotDyn            *args;
    uint32_t           argc;
    AotDyn             result;
    bool               started, joined, failed;
    char              *error;     /* arena copy of a thrown message */
    struct AotThread  *next;      /* registry for join-all at exit */
} AotThread;
```

Wrapper for `func add(a: i64, b: i64): i64`:

```c
static AotDyn aot_wk0(AotDyn *a, uint32_t n) {
    (void)n;
    return aot_box_int(add(aot_dyn_int(a[0]), aot_dyn_int(a[1])));
}
```

For a void result the wrapper calls the function and returns
`aot_box_nil()`. For a string result it returns `aot_box_str(v)`. Handle
parameters use `aot_dyn_chan`/`aot_dyn_shared`/`aot_dyn_atom` and are boxed
with the matching `aot_box_*` at the call site.

Start (the registry is only touched by the main thread, which also calls
`aot_threads_join_all`):

```c
static AotThread *aot_threads;

static AotThread *aot_thread_start(AotWorkerFn fn, AotDyn *args,
                                   uint32_t argc) {
    AotThread *t = (AotThread *)aot_zalloc(sizeof *t);
    t->fn = fn; t->args = args; t->argc = argc;
    t->next = aot_threads;          /* global registry, main thread only */
    aot_threads = t;
    if (pthread_create(&t->tid, NULL, aot_thread_main, t) != 0) {
        aot_throw("cannot start thread");
    }
    t->started = true;
    return t;
}
```

Thread entry point installs a top-level handler so an uncaught throw does not
exit the process:

```c
static void *aot_thread_main(void *p) {
    AotThread *t = (AotThread *)p;
    AotTryFrame frame;
    AotTryFrame *saved = aot_try_top;
    frame.prev = saved;
    aot_try_top = &frame;
    if (setjmp(frame.env) == 0) {
        t->result = t->fn(t->args, t->argc);
    } else {
        t->failed = true;
        t->error = aot_strdup(aot_error_value ? aot_error_value : "thread failed");
    }
    aot_try_top = saved;
    return NULL;
}
```

Join:

```c
static AotDyn aot_thread_join(AotThread *t) {
    if (!t->started) aot_throw("thread was not started");
    if (!t->joined) {
        pthread_join(t->tid, NULL);
        t->joined = true;
    }
    if (t->failed) aot_throw(t->error);
    return t->result;
}
```

`join()` is idempotent and returns the cached result; a failed thread rethrows
its message on every join. This matches the VM's "thread failed" behavior and
is stronger because AOT can carry the child's message.

Type rules:

- Arguments: `bool`/integers/`f32`/`f64`/`string`/`channel`/`Shared`/`atom`
  (the VM's `thread_arg` set). Lists, maps, classes and closures are `E0400`
  in the first slice. The wrapper boxes each argument with the callee's
  declared parameter type.
- Result: `bool`/integer/`f32`/`f64`/`string`/`void` (the VM's join rule).
  `AOT_THREAD_BASE + code` records the unbox at the `join` call; codegen emits
  `aot_dyn_int(aot_thread_join(t))`, `aot_dyn_str(...)`, etc.
- The target must be a named function; methods and closures are rejected.
- At the end of `main`, emit `aot_threads_join_all()` before
  `aot_arena_destroy()`, so no thread can outlive the arena.

### 5.5 Shared

`Shared(v)` is a mutex-protected dynamic cell. First-slice payloads are
`bool`/integers/`f32`/`f64`/`string`. The VM deep-copies lists, maps and
classes; AOT defers that (it would need a deep-copy walker or a second arena
format) and rejects aggregates in `Shared` with `E0400`.

```c
typedef struct AotShared {
    pthread_mutex_t lock;
    AotDyn          val;
} AotShared;
```

Helpers:

```c
static AotShared *aot_shared_new(AotDyn init);
static AotDyn     aot_shared_get(AotShared *s);
static void       aot_shared_set(AotShared *s, AotDyn v);  /* tag must match */
static AotDyn     aot_shared_add(AotShared *s, AotDyn v);  /* int/float only */
/* one specialization per callback type T:
 * aot_shared_lock_i64, aot_shared_lock_f64, aot_shared_lock_bool,
 * aot_shared_lock_str */
```

`set` requires the new tag to equal the current tag, as in `vm_shared.c`;
otherwise it throws `"Shared.set type mismatch"`. `add` accepts the same
numeric tag and returns the new value. `get` returns a copy of the `AotDyn`
(strings are immutable arena pointers).

`lock(f)`:

- The callback must be a closure with signature `(T) -> T`, where `T` is
  `bool`/integer/`f32`/`f64`/`string`; named functions and lambdas both work.
- The helper is emitted per `T` (reusing the closure call helper):
  ```c
  static int64_t aot_shared_lock_i64(AotShared *s, AotClosure cb) {
      pthread_mutex_lock(&s->lock);
      AotDyn cur = s->val;
      AotTryFrame f;
      AotTryFrame *saved = aot_try_top;
      f.prev = saved;
      aot_try_top = &f;
      int64_t out;
      if (setjmp(f.env) != 0) {
          aot_try_top = saved;
          pthread_mutex_unlock(&s->lock);
          aot_throw(aot_error_value);
      }
      out = aot_call_s0(cb, aot_dyn_int(cur));
      aot_try_top = saved;
      s->val = aot_box_int(out);
      pthread_mutex_unlock(&s->lock);
      return out;
  }
  ```
- If the callback returns `AOT_VOID` (a `func(x: i64) { ... }` with no return
  annotation), the old value is kept. The VM's "return nil keeps old" rule
  also needs `N_NIL` support; that is a follow-up.
- A `throw` inside the callback is caught by the lock helper's `setjmp`, which
  unlocks before rethrowing. Nested locks work because each helper has its own
  frame. This removes the need for a thread-local lock stack in the first
  slice.
- `yield`/`await` inside a lock callback is not a deadlock in AOT because
  tasks are synchronous and `yield` is a no-op; it is documented rather than
  rejected.

### 5.6 Channels

`channel(cap)` creates a bounded FIFO of dynamic values. Capacity must be
`1…1048576`, matching `vm_channel.c`. First-slice payloads are
`nil`/`bool`/integers/`f32`/`f64`/`string`; handles, lists, maps and classes
are rejected by `send`'s static type check.

```c
typedef struct AotChan {
    pthread_mutex_t lock;
    pthread_cond_t  not_empty;
    pthread_cond_t  not_full;
    AotDyn         *buf;
    size_t          cap, count, head;
    bool            closed;
} AotChan;
```

Helpers:

```c
static AotChan *aot_chan_new(int64_t cap);
static void     aot_chan_send(AotChan *c, AotDyn v);
static AotDyn   aot_chan_recv(AotChan *c);
static void     aot_chan_close(AotChan *c);
```

- `send` blocks while full and not closed; `pthread_cond_signal(not_empty)`.
- `recv` blocks while empty and not closed; `pthread_cond_signal(not_full)`.
- `close` broadcasts both conditions and sets `closed`.
- `send` on a closed channel throws `"send on a closed channel"` (VM runtime
  error).
- `recv` on a closed, drained channel returns `AotDyn` nil (VM behavior).
  Printing it gives `"nil"`; using it in arithmetic unboxes and throws
  `"nil value"`.
- Strings are immutable arena pointers; no per-channel string copy is needed.
  This is a deliberate simplification of the VM's channel-owned copy, enabled
  by the global arena.

`select` and `wait until` are not in the first slice. `select` needs a list of
channel handles (AOT lists cannot hold handles yet) and a multi-wait
implementation; `wait until` lowers to `while !cond { yield() }`, which would
spin because AOT has no preemption. Both are `E0400` with a pointer to this
section.

### 5.7 Tasks: `spawn` / `await`

`spawn f(args)` is an `N_UNARY` like `thread`. The VM defers the call and
preempts after an instruction quantum. AOT has no VM stack to suspend and no
continuation machinery, so the realistic subset is **deferred synchronous
execution**:

```c
typedef struct AotTask {
    AotWorkerFn fn;
    AotDyn     *args;
    uint32_t    argc;
    AotDyn      result;
    bool        started, done, failed;
    char       *error;
} AotTask;
```

- `spawn` allocates the task and stores boxed arguments; it does not call the
  function.
- `await` runs the function to completion on the calling thread, caches the
  result, and returns it. A second `await` returns the cached result without
  running again.
- A throw inside the task is caught at the task boundary and rethrown by
  `await` (with the same string).
- Nested `await` in a spawned function runs the inner task synchronously and
  returns; this matches the observable result for programs that only await.
- `yield()` is a no-op (the VM's main context is not preempted either).
- A task that is never awaited never runs. The VM's "unobserved failed task is
  reported at the end" behavior is not implemented; document it.

This supports the common `spawn work(...)`, `t.await()` pattern and the VM's
cached-result test (`tests/lang/24-tasks.x`), but **not** interleaving or
quantum preemption. Programs that rely on two tasks making progress without an
await are out of the AOT subset. This is the main semantic caveat of the
concurrency workstream and must be repeated in the book.

Type rules: same as `thread` arguments/results (`AOT_TASK_BASE + ret code`).
`await` emits the matching `aot_dyn_*` unbox helper. The target is a named
function.

### 5.8 Error propagation summary

| Site | Mechanism | Result |
|---|---|---|
| any AOT expression | `aot_throw(msg)` | `longjmp` to innermost frame in this thread |
| uncaught in `main` | print `uncaught: msg`, `exit(1)` | process failure |
| uncaught in a thread | thread boundary catches, stores `error` | `join` rethrows |
| uncaught in a task | task boundary catches, stores `error` | `await` rethrows |
| `Shared.set`/`add` type mismatch | `aot_throw` | catchable |
| `Shared.lock` callback throw | helper unlocks then rethrows | lock never leaked |
| closed channel `send` | `aot_throw` | catchable |
| dynamic unbox mismatch | `aot_throw("type mismatch")` | catchable |
| map missing key | `aot_throw("map key not found")` | catchable |
| atom bad order/`acqrel` | `aot_throw("invalid memory order")` | catchable |
| arena OOM | `aot_throw("out of memory")` | catchable if a frame exists |

`aot_try_top`/`aot_error_value` are `_Thread_local`, so threads never share a
handler chain.

### 5.9 Realistic subset and non-goals

Realistic, in delivery order:

1. `atom T` for bool/int/float.
2. `thread`/`join` with primitive/string/handle arguments and
   primitive/string results.
3. `Shared` of primitives/strings, `get`/`set`/`add`.
4. Channels of primitives/strings with `send`/`recv`/`close`.
5. `spawn`/`await` as deferred synchronous tasks.
6. `Shared.lock` with typed closures and unlock-on-throw.

Out of scope for this workstream:

- preemptive/cooperative task interleaving, `BLOW_QUANTUM`, `yield` semantics;
- `wait until`;
- `select` (receive/send/default/timeout);
- `Shared` deep copies of lists/maps/classes and zero-copy slice views;
- channels carrying classes/lists/maps or handles;
- closures crossing threads;
- thread-local GC or a per-thread heap; AOT has one global arena.

### 5.10 Tests

`tests/aot/22-atom.x`:

```x
val a = atom(0)
print(a.load(relaxed))
a.store(5, release)
print(a.load(acquire))
val b = atom(true)
b.store(false, seqcst)
print(b.load(seqcst))
val f = atom(1.5)
f.store(2.5, seqcst)
print(f.load(relaxed))
```

Expected:

```text
0
5
false
2.5
```

`tests/aot/23-thread.x`:

```x
func add(a: i64, b: i64): i64 = a + b
func tag(s: string): string = s + "!"

val t = thread add(20, 22)
print("joined:", t.join(), t.join())
val u = thread tag("hi")
print("tag:", u.join())
```

Expected:

```text
joined: 42 42
tag: hi!
```

`tests/aot/24-shared.x`:

```x
func bump(c: Shared, n: i64): i64 {
    var i = 0
    while i < n {
        c.add(1)
        i = i + 1
    }
    return n
}

val counter = Shared(0)
val a = thread bump(counter, 50)
val b = thread bump(counter, 50)
print(a.join(), b.join())
print(counter.get())
counter.set(100)
print(counter.get())
```

Expected:

```text
50 50
100
100
```

`tests/aot/25-channel.x`:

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
ch.close()
print(ch.recv())
```

Expected:

```text
6 4
nil
```

`tests/aot/26-task.x` (the atom proves the task did not run before `await`):

```x
func work(x: i64, f: atom i64): i64 {
    f.store(1, release)
    return x * 2
}

val flag = atom(0)
val t = spawn work(5, flag)
print("before:", flag.load(acquire))
print("await:", t.await())
print("again:", t.await())
print("after:", flag.load(acquire))
```

Expected:

```text
before: 0
await: 10
again: 10
after: 1
```

`tests/aot/27-lock.x`:

```x
func inc(x: i64): i64 = x + 1
func bump(c: Shared, n: i64): i64 {
    var i = 0
    while i < n {
        c.lock(func(x: i64): i64 { return x + 1 })
        i = i + 1
    }
    return n
}

val counter = Shared(0)
print(counter.lock(inc))
val a = thread bump(counter, 25)
val b = thread bump(counter, 25)
print(a.join(), b.join())
print(counter.get())
```

Expected:

```text
1
25 25
51
```

---

## 6. FFI: `extern func` and `native c`

### 6.1 What the VM does, and what AOT should do

The VM lowers `extern func` to a call by name resolved through
`blow_register` or a `<out>.native.so` sidecar. `native c` blocks are
extracted to `<out>.native.c`; `blow build --link` generates a bridge, builds
the shared object with `--no-undefined`, and maps compiler errors to
`E0902`/`E0903`.

AOT does not need `dlopen`: the generated C is compiled with the native source
in the same translation unit. Therefore:

- `extern func` becomes a normal C prototype, and calls are normal C calls;
- `native c` text is embedded verbatim in the generated `.c` file;
- `--exe` compiles the single translation unit with `cc`;
- linker/compiler diagnostics are mapped to the same `E0902`/`E0903` codes
  and spans.

This keeps the VM's source surface unchanged and removes the sidecar from the
AOT path.

### 6.2 Type and ABI rules

| X type | C type in the prototype | Call-site conversion |
|---|---|---|
| `bool` | `bool` | none |
| `i8`/`i16`/`i32`/`i64` | `int8_t`/`int16_t`/`int32_t`/`int64_t` | cast argument; widen result to `int64_t` |
| `u8`/`u16`/`u32`/`u64` | `uint8_t`…`uint64_t` | cast argument; result cast to `int64_t` |
| `usize` | `size_t` | cast |
| `f32`/`f64` | `float`/`double` | cast argument; result to `double` |
| `string` | `const char *` | pass pointer; returned pointer copied into the arena |

Rejected with `E0400`: classes, enums, interfaces, lists, maps, `channel`,
`Shared`, `atom`, closures, `ptr`/`slice`, `void` parameters (a `void` return
is allowed). The AOT runtime can only guarantee the layout of the types above.

Important detail: AOT collapses all integer parameters to `int64_t` in the
script. The FFI table keeps the original `TypeId` so the prototype uses the
declared width (`i32` -> `int32_t`) and the call site casts to that width.
Without this, an extern declared as `i32` but defined as `int32_t` would be
called with a 64-bit argument and the ABI check would be meaningless.

String rules:

- Parameter strings are borrowed, NUL-terminated, valid for the call.
- A returned `const char *` is copied into the arena by
  `aot_str_from_c(ptr, "native returned NULL")`; `NULL` throws.
- A native function must not retain a parameter string pointer.
- `native c` code must not call `free` on an AOT string.

Name rules: the extern name must be a plain C identifier
(`[A-Za-z_][A-Za-z0-9_]*`), must not be `main`, and must not start with
`aot_` or `Aot`. Duplicate extern names are `E0400`. Native blocks must not
define `main` or collide with `aot_*` helpers.

### 6.3 Collection and emission

`aot_collect_externs` walks the program declarations:

```c
typedef struct {
    StrId    name;
    char     cname[128];
    NodeId   node;
    uint32_t nparams;
    TypeId   ptype[AOT_MAX_PARAM];
    AotType  pval[AOT_MAX_PARAM];
    TypeId   ret_type;
    AotType  ret;
} AotExtern;
```

It records the exact `TypeId` for width-sensitive emission, and rejects
unsupported types/names/duplicates. `aot_emit` emits prototypes before
function definitions:

```c
extern int64_t native_add(int64_t a, int64_t b);
extern int32_t native_scale(int32_t x);
extern const char *native_tag(void);
```

Zero-parameter externs use `(void)`, matching C.

`N_CALL` to an extern:

```c
if (extern index >= 0) {
    /* emit (int64_t) */ fputs("(int64_t)", out); /* or bool/double/string */
    fprintf(out, "%s(", ext->cname);
    for each arg:
        emit "(int32_t)("; aot_expr_as(arg, ext->pval[i], &t); emit ")";
    fputc(')', out);
    *type = ext->ret;
}
```

For a string result, emit
`aot_str_from_c((const char *)native_tag(), "native returned NULL")`.
For `void`, the call is a statement; using it as a value is `E0400`.
`aot_infer` returns `ext->ret` for such a call so surrounding expressions type
correctly.

`native c` embedding: `CliCompiled` already carries `native_c`/`native_len`
(`cli_compile.h`). `aot_emit` needs the text (new parameter or a field in
`Aot`), and writes:

```c
/* ---- begin native c ---- */
<verbatim text>
/* ---- end native c ---- */
```

early in the file, after the standard includes and before AOT helper
definitions, so `#include` lines and function definitions are at file scope.

### 6.4 Link-step design

- `blow aot file.x out.c`: emits a self-contained `.c`. No compile, no ABI
  check yet; the user compiles it. The file contains the native text, so there
  is no sidecar.
- `blow aot --exe file.x app`: writes the temporary `.c`, then invokes:
  ```
  cc -std=c11 -O2 -o app file.c -lm [-pthread]
  ```
  `-pthread` is added when `has_concurrency`. `-lm` is already present in
  `cli_native_exe`.
- Diagnostics: capture the compiler log, call the existing
  `cli_native_diag(&c.ast, c.program, &c.diags, log)` (or a small AOT
  equivalent), print the diagnostics with spans, and suppress the raw log
  unless no diagnostic matched. `conflicting types` ->
  `E0903` ("native signature mismatch"), `undefined reference` -> `E0902`
  ("unresolved native symbol").
- External libraries are not supported in this slice: an extern must be
  defined by a `native c` block. A future `--link <obj|lib>` flag can pass
  extra objects/libraries to the same `cc` invocation; the current CLI has no
  extra-argument syntax, so it is better to defer than to invent one.

### 6.5 Integration points

| File | Change |
|---|---|
| `aot.h` | `AotExtern`, `aot_collect_externs`, `aot_extern_call`, `aot_c_type_id` |
| `aot.c` | collect externs; accept `N_EXTERN`/`N_NATIVE` instead of erroring; emit native text and prototypes |
| `aot_expr.c` | extern call branch; `N_IDENT` extern is not a value |
| `aot_infer.c` | extern call return type |
| new `aot_extern.c` | collection, exact C type mapping, prototype emission, call emission |
| `src/cli/aot_cmd.c` | pass `native_c` to `aot_emit`; map compiler log diagnostics |
| `src/cli/native_cc.c/.h` | add `-pthread` when requested; keep the existing argv style |
| `Makefile` | add `src/aot/aot_extern.c` |

### 6.6 Acceptance test

`tests/aot/21-extern.x`:

```x
native c {
    #include <stdint.h>

    int64_t native_add(int64_t a, int64_t b) {
        return a + b;
    }
    int32_t native_scale(int32_t x) {
        return x * 3;
    }
    const char *native_tag(void) {
        return "tag";
    }
}

extern func native_add(a: i64, b: i64): i64
extern func native_scale(x: i32): i32
extern func native_tag(): string

print(native_add(20, 22))
print(native_scale(14))
print(native_tag())
```

Expected:

```text
42
42
tag
```

The existing `tests/aot/run.sh` compiles the single generated file, so
embedding the native text keeps the harness unchanged.

---

## 7. Ownership and deallocation

### 7.1 Options

| Option | Mechanism | Exception safety | Cross-thread | Cost/complexity | Verdict |
|---|---|---|---|---|---|
| Leak by design | `malloc`, never free | perfect (nothing to clean) | safe with immutable strings | unbounded for long-lived tools | current; only for short-lived CLI |
| **Arena** | bump chunks, free at exit | perfect (no per-value destructors) | global arena + mutex | simple; list growth wastes old blocks | **recommended** |
| Reference counting | header before payload, atomic refs | needs `decref` on every `longjmp` path | safe | invasive; every assignment/return/capture emits refcount ops | defer |
| Explicit free | ownership analysis, destructors | no destructors in X; `longjmp` skips cleanup | hard | highest risk of UAF/double-free | reject |

### 7.2 Recommendation: one arena, no per-value free

For a short-lived CLI subset, an arena is the only option that is both
exception-safe and thread-safe without a full ownership analysis.

```c
typedef struct AotChunk {
    struct AotChunk *next;
    size_t           used, cap;
    unsigned char    data[];
} AotChunk;

typedef struct {
    AotChunk       *head;
    size_t          total, limit;
#ifdef AOT_CONCURRENCY
    pthread_mutex_t lock;
#endif
} AotArena;

static AotArena aot_arena;

static void  aot_arena_init(void);
static void *aot_alloc(size_t n);      /* 16-byte aligned, mutex when needed */
static void *aot_zalloc(size_t n);
static char *aot_strdup(const char *s);
static void  aot_arena_destroy(void);
```

Rules:

- `aot_alloc` rounds to 16 bytes, serves from the current chunk, and allocates
  a new chunk of at least 64 KiB when needed. Large requests get their own
  chunk.
- With `AOT_CONCURRENCY`, the arena has a `pthread_mutex_t` initialized in
  `aot_arena_init`; every allocation locks/unlocks. Strings and maps are then
  safe to share across threads because their bytes are stable and immutable
  (maps are mutated only by the owning thread unless the program uses an
  external lock).
- `BLOW_AOT_MAX_BYTES` (optional, mirroring `BLOW_MAX_BYTES`) caps `total`;
  exceeding it throws `"out of memory"` after unlocking, so a surrounding
  `try` can catch it.
- Strings, lists, maps, closure environments, map data, channel buffers,
  `Shared`/`atom`/task/thread objects all use the arena. `pthread` itself
  still uses its own allocations.
- There is no per-value `free` in generated code (the only `free` is the
  chunk walk in `aot_arena_destroy`). At the end of `main`:
  ```c
  aot_threads_join_all();
  aot_arena_destroy();
  return 0;
  ```
  `aot_arena_destroy` walks the chunk list and frees it, which keeps
  LeakSanitizer quiet for the generated process.
- `AotList` becomes a pointer (`AotList *`) so `val b = a` aliases the same
  header and `b.push(x)` is visible through `a`, matching the VM. `aot_alloc`
  growth copies the old buffer and abandons it; total list memory is at most
  about `2×` the final capacity.
- `AotMap` is already a pointer; its `data` buffer is arena-allocated and
  abandoned on growth.
- Class values stay by value; a class local in a `try` function is discussed
  below.

### 7.3 Exceptions and `setjmp`

`longjmp` skips C cleanup, so the arena design must never need cleanup per
value. It does need two non-memory cleanups:

1. **Locks.** Every `Shared.lock` helper has its own `setjmp`; on the throw
   path it unlocks and rethrows (section 5.5). There is no global lock stack
   in the first slice.
2. **`volatile` locals.** C says automatic variables changed between `setjmp`
   and `longjmp` are indeterminate after the jump unless declared `volatile`.
   The current generated code has this bug: `tests/aot/14-try.x` modifies loop
   variables inside `try` and reads them after `catch`. Slice A0 fixes it with
   a conservative local policy:
   - functions containing a `try` emit scalar locals and pointer/handle
     locals with top-level `volatile`
     (`volatile int64_t v0;`, `AotList * volatile v1;`,
     `const char * volatile v2;`);
   - class locals in such functions are promoted to arena-backed pointers
     (`cls0 *v = aot_alloc(sizeof *v); *v = ...;`), so the pointer variable is
     volatile but the pointee is ordinary memory and method receivers remain
     `cls0 *`;
   - interface locals stay value structs with a top-level `volatile`; before a
     dispatch call, copy to a plain `AotIfaceVal` temporary and pass its
     address, avoiding `volatile`-qualified receiver types;
   - enum payload structs are read through a fresh temporary before use;
   - try frames record the lock depth only if a later slice reintroduces
     nested lock scopes that outlive the callback.

This is conservative (`try`-containing functions may be slower), but it makes
the AOT exception model correct rather than relying on compiler luck.

### 7.4 Interaction with threads

The global arena (rather than per-thread arenas) is chosen specifically so a
string sent through a channel or stored in `Shared` stays valid after the
sending thread exits. `aot_arena_destroy` is called only after
`aot_threads_join_all`; a thread that is still running while `main` exits is a
program bug and is joined first.

`AotDyn` values copied into channels/`Shared` are either scalars or immutable
string pointers; no deep copy is needed. `Shared` of lists/maps/classes would
need a deep copy and is deferred.

---

## 8. Implementation order

Each slice is independently testable with the existing harness (`blow aot`
then `cc` and diff against `.expected`). Slices are ordered so that later work
does not have to undo earlier representation choices.

### A0 — Arena, `AotList *`, exception-safe locals

**Why first:** maps, closures, channels and threads all allocate. Changing the
list representation now avoids a second migration later.

**Files:**
- `src/aot/aot.c` — emit arena and list/string helpers; `main` init/destroy;
  thread-local try state; forward declaration of `aot_throw`.
- `src/aot/aot.h` — prototypes for emitted helpers are strings inside
  `aot.c`, but add any emitter-side flags (`has_try`, `has_concurrency`).
- `src/aot/aot_list.c` — `AotList *` helpers.
- `src/aot/aot_class.c` — `aot_ctype` list pointer.
- `src/aot/aot_loop.c` — `->len`/`aot_list_at` for the pointer form.
- `src/aot/aot_builtin.c` — `len`/`str` for the pointer form.
- `src/aot/aot_stmt.c` — zero initializer.
- `src/aot/aot_try.c` — `_Thread_local` state; forward declaration.
- `tests/aot/run.sh` — honor `CFLAGS`/`LDFLAGS` variables so the test host can
  add sanitizers; keep `-std=c11 -O2`.
- new tests `15-alloc.x`, `16-list-ref.x`.

**Acceptance:**
- All 14 existing tests still pass unchanged.
- `15-alloc` (2000 concatenations + 1000 pushes) prints the expected lengths.
- `16-list-ref` prints `3 3 3` (alias semantics).
- On the test host, the AOT suite passes with
  `CFLAGS="-fsanitize=address,undefined"` and no LeakSanitizer report at exit
  (the arena is destroyed; threads are joined).

`15-alloc.x`:

```x
var s = ""
var i = 0
while i < 2000 {
    s = s + "x"
    i = i + 1
}
var xs = [1, 2, 3]
var j = 0
while j < 1000 {
    xs.push(j)
    j = j + 1
}
print(len(s), len(xs), xs[0], xs[1002])
```

Expected: `2000 1003 1 999`.

`16-list-ref.x`:

```x
val a = [1, 2]
val b = a
b.push(3)
print(len(a), len(b), a[2])
```

Expected: `3 3 3`.

### A1 — Map core (string keys, scalar values)

**Files:** `aot.h`, `aot.c`, new `aot_map.c`, `aot_expr.c`, `aot_infer.c`,
`aot_stmt.c`, `aot_builtin.c`, `aot_loop.c`, `aot_class.c`, `Makefile`.
**Test:** `17-map.x`.

**Acceptance:** exact output above; map aliasing
(`val b = a; b["x"] = 1; print(a["x"])`) prints `1`; updating an existing key
keeps insertion order; `len`/`has`/`delete`/`keys`/`for k,v` work.

### A2 — Map keys, missing-key errors, value widening

**Files:** `aot_map.c`, `aot_expr.c`, `aot_infer.c`, `aot_stmt.c`,
`aot_class.c`.
**Test:** `18-map-keys.x`.

**Acceptance:** integer and bool keys; missing key throws
`"map key not found"` and is caught; `values()`; class/enum/list values can be
added after the map has a stable `vsz`/`memcpy` path, with a dedicated test.

### A3 — Closures

**Files:** `aot.h`, `aot.c`, new `aot_closure.c`, `aot_expr.c`,
`aot_infer.c`, `aot_class.c`, `aot_stmt.c`, `Makefile`.
**Tests:** `19-closure.x`, `20-closure-capture.x`.

**Acceptance:** exact outputs; by-value capture; named function value;
closure call through an arbitrary callee expression; `self` capture and
`any` closures are rejected with `E0400` (negative test to be added to the
AOT diagnostics suite).

### A4 — FFI: `extern func` + `native c`

**Files:** `aot.h`, new `aot_extern.c`, `aot.c`, `aot_expr.c`,
`aot_infer.c`, `src/cli/aot_cmd.c`, `src/cli/native_cc.c/.h`, `Makefile`.
**Test:** `21-extern.x`.

**Acceptance:** exact output; `i32` prototype is `int32_t`; a missing symbol
reports `E0902`; a conflicting prototype reports `E0903`; the generated `.c`
compiles with the host `cc` and includes the native text.

### C1 — Atoms

**Files:** `aot.h`, `aot.c`, new `aot_atom.c`, `aot_expr.c`, `aot_infer.c`,
`aot_class.c`, `aot_builtin.c`, `Makefile`.
**Test:** `22-atom.x`.

**Acceptance:** exact output; `acqrel` is rejected at runtime; store type
mismatch is `E0400` at emit time; `atom i64` parameter type resolves.

### C2 — Threads and `join`

**Files:** `aot.h`, `aot.c`, new `aot_worker.c`/`aot_thread.c`,
`aot_expr.c`, `aot_infer.c`, `src/cli/native_cc.c` (`-pthread`),
`tests/aot/run.sh` (`-pthread`), `Makefile`.
**Test:** `23-thread.x`.

**Acceptance:** exact output; double join is idempotent; a throwing thread
rethrows at join; the process joins all threads before destroying the arena.

### C3 — `Shared`

**Files:** `aot.h`, `aot.c`, new `aot_shared.c`, `aot_expr.c`,
`aot_infer.c`, `Makefile`.
**Test:** `24-shared.x`.

**Acceptance:** exact output; `set` type mismatch throws; `add` on float
works; `Shared` of a list is `E0400`.

### C4 — Channels

**Files:** `aot.h`, `aot.c`, new `aot_chan.c`, `aot_expr.c`,
`aot_infer.c`, `Makefile`.
**Test:** `25-channel.x`.

**Acceptance:** exact output; blocking send/recv; close wakes waiters;
recv after close+drain returns dynamic nil; send after close throws.

### C5 — Tasks (`spawn`/`await`)

**Files:** `aot.h`, `aot.c`, new `aot_task.c`, `aot_expr.c`,
`aot_infer.c`, `Makefile`.
**Test:** `26-task.x`.

**Acceptance:** exact output, including the atom flag proving deferral;
double await returns the cached result; a throwing task rethrows at await.

### C6 — `Shared.lock`

**Files:** `aot_shared.c` (lock helpers), `aot_closure.c` (typed callback
call helpers), `aot_expr.c`/`aot_infer.c` (method dispatch).
**Test:** `27-lock.x`.

**Acceptance:** exact output; named function and lambda callbacks; a callback
that throws unlocks and the caller catches; nested lock test (a lock callback
calling another `lock` on a different cell) passes.

### Top three to schedule next

1. **A0 — arena + `AotList *` + exception-safe locals.** It is the foundation
   for every later allocation and fixes two existing correctness gaps
   (list aliasing and `setjmp` locals).
2. **A1/A2 — maps.** Highest user-visible value and the first exercise of the
   extended `AotType` ranges; small enough to land quickly.
3. **A3 — closures.** Required for `Shared.lock`, `apply`-style code and
   function values; independent of concurrency, so it can proceed in parallel
   with A4 (FFI).

After that: A4 (FFI), C1–C2 (atoms/threads), C3–C4 (`Shared`/channels), then
C5–C6 (tasks/lock).

---

## 9. Risks

1. **`AotType` predicate ranges.** `aot_is_iface` currently treats every tag
   `>= 3000` as an interface. Adding map/concurrency ranges without upper
   bounds silently miscompiles or rejects valid values. Fix predicates in A0
   before adding tags.
2. **`aot_ctype` default.** The `default: return "int64_t"` fallback hides
   unsupported tags and produces ABI/type errors far from the source. Make
   unknown tags an emitter error in A0.
3. **`setjmp` locals.** As described in 7.3, the current code reads locals
   changed inside `try` after `longjmp`. This is undefined behavior and must
   be fixed before the AOT suite claims exception safety.
4. **Thread-local exception state.** A global `aot_try_top` in a threaded
   program lets one thread longjmp into another thread's stack. Make both
   state variables `_Thread_local` before any `thread` test.
5. **Arena vs per-thread heaps.** A per-thread arena would invalidate strings
   sent through channels/`Shared` after the sender exits. The global arena
   plus mutex is the only safe simple choice; document the serialization cost.
6. **Map missing-key semantics.** AOT throws where the VM returns `nil`.
   Tests and the book must show `has(k)`; otherwise ported programs behave
   differently.
7. **Closure emission order.** Lambda bodies cannot be written inline.
   Capture discovery must not mutate the enclosing symbol table, and the
   body queue must terminate. The verifier's one-level capture rule keeps
   this bounded.
8. **`AotClosure` function-pointer casts.** Calling a `void (*)(void)` cast
   back to its exact prototype is a deliberate representation. If a target
   compiler diagnoses this under `-Wcast-function-type`, either suppress it
   locally or switch to per-signature typedefs with a signature pre-pass.
9. **FFI widths.** AOT's internal `int64_t` collapse is not the C ABI.
   Prototypes and call casts must use the declared `TypeId`, or `i32`/`u8`
   externs will be ABI-wrong and the "signature check" will miss it.
10. **FFI string ownership.** AOT cannot know whether a returned `const char *`
    is static, arena, or malloc'd. The design copies it and documents the
    borrowed-parameter rule; native code must not retain script strings.
11. **Task semantics.** Synchronous tasks are not the VM's preemptive tasks.
    Any test that relies on interleaving will fail; the book must mark
    `BLOW_QUANTUM`/`yield` as VM-only for AOT.
12. **Channel dynamic payloads.** `recv` is dynamically typed; unboxing can
    throw at runtime. This is the same as the VM but moves type errors from
    compile time to `try`/catch. Document the pattern `var x: i64 = ch.recv()`.
13. **`Shared` deep copies.** AOT `Shared` of lists/maps/classes is rejected,
    while the VM supports it. Porting `tests/lang/45-shared-map.x` is not
    possible in this workstream.
14. **No module globals.** Top-level bindings are `main` locals; functions
    cannot see them. Concurrency examples must pass handles explicitly, and
    tests that rely on globals (`tests/lang/24-tasks.x`) need adaptation.
15. **pthread portability.** Generated concurrency code is POSIX-only, like
    the VM. `-pthread` must be added to both `--exe` and the AOT test runner.
16. **Arena growth.** Copy-on-grow lists allocate `~2×` the final capacity
    and abandon old buffers. Fine for a CLI; not a service runtime.
17. **Reserved identifiers in `native c`.** Embedding native text in the same
    TU can collide with `aot_*`, `Aot*`, `main`, or helper names. Enforce the
    naming rule in the emitter and document it.
18. **Thread lifetime and result ownership.** Unjoined threads must be joined
    before arena destruction; a failed thread's message is arena-allocated and
    remains valid until the join. `join` after `arena_destroy` is a bug.
    `aot_thread_start` must link every thread into a registry so
    `aot_threads_join_all` can find it.

## 10. Non-goals

- Preemptive or cooperative task scheduling, `BLOW_QUANTUM`, real `yield`
  interleaving, `wait until`.
- `select` with receive/send/default/timeout cases.
- `Shared` deep copies of lists, maps, classes or interface values;
  zero-copy slice/pointer views.
- Channels carrying classes, lists, maps or handles; channel `select`.
- Closures across threads; closure-typed class fields/enum payloads;
  `any`-typed closures.
- Reference counting, GC, destructors, weak references, finalizers.
- Pointers, slices, device classes, `raw`, host grants, `@repr(C)` layout
  intrinsics in AOT.
- Inheritance (not in X), nested classes, interface fields, class/interface
  casts.
- Non-string throws; structured error values/codes in the AOT runtime.
- A general `any` value; `AotDyn` is only a boundary payload.
- Windows threading or a non-POSIX AOT profile.
- External library linking (`-lfoo`) for FFI; only `native c` definitions.
- Map dot-access (`m.name`) and map `str`/`print` rendering in the first
  slices.

## 11. File-change matrix

| Slice | New files | Changed files | Tests |
|---|---|---|---|
| A0 arena | — | `src/aot/aot.c`, `aot.h`, `aot_list.c`, `aot_class.c`, `aot_loop.c`, `aot_builtin.c`, `aot_stmt.c`, `aot_try.c`, `tests/aot/run.sh` | `15-alloc`, `16-list-ref` |
| A1 map core | `src/aot/aot_map.c` | `aot.h`, `aot.c`, `aot_expr.c`, `aot_infer.c`, `aot_stmt.c`, `aot_builtin.c`, `aot_loop.c`, `aot_class.c`, `Makefile` | `17-map` |
| A2 map keys | — | `aot_map.c`, `aot_expr.c`, `aot_infer.c`, `aot_stmt.c`, `aot_class.c` | `18-map-keys` |
| A3 closures | `src/aot/aot_closure.c` | `aot.h`, `aot.c`, `aot_expr.c`, `aot_infer.c`, `aot_class.c`, `aot_stmt.c`, `Makefile` | `19-closure`, `20-closure-capture` |
| A4 FFI | `src/aot/aot_extern.c` | `aot.h`, `aot.c`, `aot_expr.c`, `aot_infer.c`, `src/cli/aot_cmd.c`, `src/cli/native_cc.c/.h`, `Makefile` | `21-extern` |
| C1 atoms | `src/aot/aot_atom.c` | `aot.h`, `aot.c`, `aot_expr.c`, `aot_infer.c`, `aot_class.c`, `aot_builtin.c`, `Makefile` | `22-atom` |
| C2 threads | `src/aot/aot_worker.c`, `src/aot/aot_thread.c` | `aot.h`, `aot.c`, `aot_expr.c`, `aot_infer.c`, `src/cli/native_cc.c`, `tests/aot/run.sh`, `Makefile` | `23-thread` |
| C3 Shared | `src/aot/aot_shared.c` | `aot.h`, `aot.c`, `aot_expr.c`, `aot_infer.c`, `Makefile` | `24-shared` |
| C4 channels | `src/aot/aot_chan.c` | `aot.h`, `aot.c`, `aot_expr.c`, `aot_infer.c`, `Makefile` | `25-channel` |
| C5 tasks | `src/aot/aot_task.c` | `aot.h`, `aot.c`, `aot_expr.c`, `aot_infer.c`, `Makefile` | `26-task` |
| C6 lock | — | `aot_shared.c`, `aot_closure.c`, `aot_expr.c`, `aot_infer.c` | `27-lock` |

Every source file must stay at or below the project's 200-line rule
(`STATUS.md`); `aot.c` is already 200 lines, so the runtime helper emitters
should be split into `aot_runtime.c`/`aot_arena.c`/`aot_dyn.c` during A0 rather
than growing `aot.c`. That split is mechanical (fprintf blocks into
functions) but is a prerequisite for the later slices.

## 12. Generated C skeleton (target shape)

```c
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#ifdef AOT_CONCURRENCY
#include <pthread.h>
#include <stdatomic.h>
#endif

/* arena, AotDyn, AotList, AotMap, AotClosure, AotChan, AotShared, AotAtom,
   AotTask, AotThread, try state */

/* native c text (if any) */

/* extern prototypes (if any) */

/* class/interface/enum/closure/worker typedefs and prototypes */

/* static function definitions */

/* lambda and worker definitions */

int main(void) {
    aot_arena_init();
    /* top-level statements */
    aot_threads_join_all();
    aot_arena_destroy();
    return 0;
}
```

This is the same shape as today's output, with the runtime section expanded
and the concurrency state made thread-local. It remains readable C99 that can
be inspected, compiled with `cc -std=c11 -O2`, and debugged with standard
tools.
