# 20. FFI, linking and the C ABI

X does not embed a C compiler in the VM. It provides a narrow, explicit bridge
to C through host functions, native sidecars and a stable value ABI. This chapter
explains that boundary.

## 20.1 Host functions

The embedding API registers a function by name:

```c
BlowfishStatus blow_register(BlowfishVM *vm, const char *name,
                             BlowfishHostFn fn, uint32_t arity, void *user);
```

The host function receives `BlowfishValue` arguments and writes a
`BlowfishValue` result. The VM finds the function by name when `extern func` is
called.

```x
extern func add(a: i64, b: i64): i64
print(add(20, 22))
```

If the name is not registered, the call is a runtime error.

## 20.2 The value ABI

`BlowfishValue` carries:

- kind: nil, bool, int, float, string, slice;
- payload: number, string pointer/length, slice data/length/permissions.

Strings are borrowed for the call; the VM copies arguments into temporary
NUL-terminated buffers. A returned string is copied into the VM heap.

Slices are borrowed views into grants. The VM validates bounds and permissions.
A returned slice is copied into VM-owned memory during the call; the native
pointer is never stored.

Struct layout and ABI version are part of the contract. A mismatch is rejected
with a rebuild message.

## 20.3 Native blocks and sidecars

```x
native c {
    #include <stdint.h>
    int64_t native_add(int64_t a, int64_t b) { return a + b; }
}

extern func native_add(a: i64, b: i64): i64
```

`blow build --link` extracts the `native c` blocks into `<out>.native.c`,
generates a bridge, compiles `<out>.native.so`, and `blow run` loads it next to
the `.neb`.

The bridge:

- includes the native source in one translation unit;
- exposes a table of wrappers and an ABI version;
- checks arity and nil arguments;
- converts values;
- maps signature conflicts to `E0903` and missing symbols to `E0902`.

## 20.4 Slices and element types

The bridge uses `BlowSlice` for `slice T` and `ptr T` parameters and results.

- C sees `data`, `len`, `perms`;
- `len` is bytes on the C side;
- X sees elements and an element kind;
- numeric, string and fixed-layout class elements are supported;
- a result must contain a whole number of elements;
- strings are copied into VM-owned strings;
- class elements use the same field layout as the script.

A native result is never trusted: null pointers, oversized lengths, missing read
permission and partial elements are runtime errors.

## 20.5 Linking

A native executable/shared library is the result of:

1. compiling each translation unit to an object;
2. resolving symbols;
3. laying out sections;
4. applying relocations;
5. writing ELF.

`dlopen` maps the sidecar; `dlsym` finds the table; `dladdr` checks that a symbol
is defined by the sidecar, not by libc. X rejects externs satisfied by another
library, which prevents accidental dependence on libc.

## 20.6 ABI stability

A C ABI is a promise about:

- type sizes and alignment;
- argument passing;
- return values;
- struct layout;
- symbol names;
- calling convention.

X’s sidecar ABI is versioned (`BLOW_NATIVE_ABI`). A mismatched sidecar is
rebuilt, not guessed. The public C header is the source of truth for host
functions; the bridge header is generated.

## 20.7 Common FFI bugs

- wrong argument order or width;
- returning a pointer to a temporary;
- not copying a borrowed string;
- keeping a slice pointer after the call;
- mismatched struct layout/padding;
- missing `extern "C"` (C++ name mangling);
- ABI version mismatch;
- a symbol resolved from libc instead of the sidecar.

## 20.8 FFI and safety

FFI is a trust boundary. X can check lengths and generations, but it cannot
check that C respected its own contract. A native function can corrupt memory;
the VM cannot prevent it. The `native` block is therefore an explicit,
capability-like decision.

The AOT backend currently rejects FFI; the VM and sidecar path support it.

## 20.9 What to remember

- Host functions exchange a tagged value ABI.
- Strings are copied across the boundary; slices are borrowed then copied.
- Native sidecars are shared libraries loaded by the VM.
- ABI versioning prevents silent mismatches.
- Linking is symbol resolution plus relocation.
- FFI is a trust boundary; the VM validates what it can.

Next: [operating systems and X](21-operating-systems.md).
