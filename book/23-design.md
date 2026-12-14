# 23. Design trade-offs

Every language is a set of decisions that make some programs easy and others
hard. This chapter explains X’s decisions and the alternatives it rejected.

## 23.1 Bytecode VM vs native code

X chose a VM first:

- portable across host and MCU;
- easy to inspect, validate and test;
- small runtime;
- deterministic.

The cost is interpreter dispatch and a dynamic value representation. AOT C99
adds a native path for a subset. A full native backend is future work.

**Alternative:** compile directly to machine code from day one. Faster, but the
front end and runtime would be harder to iterate on.

## 23.2 Garbage collection vs ownership

X uses mark-and-sweep plus a no-GC profile.

- GC is convenient for dynamic data and classes;
- no-GC is deterministic for firmware;
- grants handle external memory.

**Alternative:** Rust-style ownership. Stronger static guarantees, much more
complex type system and learning curve.

## 23.3 Reference classes vs value structs

Classes use reference semantics. This matches maps and dynamic dispatch, but it
means assignment does not copy objects.

**Alternative:** value semantics for classes, as in Swift/Rust structs. Better
locality and predictability, but copying large objects and identity semantics
change.

## 23.4 Name-based dispatch vs vtables

The VM dispatches methods by name. It is flexible and supports interfaces
without a vtable layout.

**Alternative:** vtables/devirtualization. Faster, but requires a stable object
layout and a more complex compiler.

## 23.5 Stack bytecode vs register bytecode

Stack bytecode is compact and easy to generate. Register bytecode has fewer
instructions and better locality.

**Alternative:** register VM or direct threading. Faster, more complex.

## 23.6 Fixed-width checks

X checks ranges on fixed-width integers. This catches overflow but costs a
comparison per assignment.

**Alternative:** wrapping arithmetic (C), saturating arithmetic, or unchecked
release mode. Each has different safety/perf trade-offs.

## 23.7 `any` vs a full type system

`any` allows dynamic values but weakens static guarantees.

**Alternative:** generics/traits, union types, `Option`/`Result`. Stronger, but
a larger language.

## 23.8 Interfaces without inheritance

X supports structural interfaces but no class inheritance.

**Alternative:** single or multiple inheritance. Reuse, but complexity and the
diamond problem.

## 23.9 No macros

X has no preprocessor or macro system.

**Alternative:** hygienic macros, comptime, templates. Powerful, but a large
implementation and cognitive cost.

## 23.10 C FFI vs a self-contained ecosystem

X links to C instead of building a package ecosystem.

**Alternative:** a package manager, a standard library, and a stable native ABI.
A much larger project.

## 23.11 Determinism vs optimization

X favors deterministic bytecode and evaluation order.

**Alternative:** more aggressive optimization with unspecified order. Faster in
some cases, harder to reproduce.

## 23.12 The cost of honesty

Documenting limitations is a design decision. A language that claims safety it
does not have is worse than one that says “this is a subset”. X’s book lists
what is missing because readers deserve to know.

## 23.13 What to remember

- Every choice favors some workloads and penalizes others.
- VM-first bought portability and testability.
- GC + no-GC covers two very different environments.
- Reference classes and name dispatch are simple but not the fastest.
- Fixed-width checks trade speed for predictable errors.
- AOT C99 is a pragmatic bridge to native code.
- Honest limits are part of the design.

Next: [glossary](24-glossary.md).
