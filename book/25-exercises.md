# 25. Exercises

Learning a language by reading is like learning to swim by watching. These
exercises move from reading code to changing the compiler. They are ordered by
difficulty, not by chapter.

## 25.1 Beginner: read and run

1. Run `blow run tests/lang/01-basic.x`. Explain every line.
2. Build the same file with `blow build` and run the `.neb`.
3. Use `blow parse` and draw the AST by hand.
4. Change a program to trigger `E0203` and read the diagnostic.
5. Write a program that prints a table using `for` and string concatenation.
6. Write a function with an expression body and one with a block body.
7. Create a class with two fields and a method; mutate one field with `var`.
8. Create a payload enum and match every variant.
9. Write an interface and two classes that satisfy it.
10. Trigger a fixed-width range error and catch it with `try`.

## 25.2 Intermediate: semantics

11. Compare `val` and `var` field mutation. Why does the verifier reject one?
12. Write a program that shows left-to-right evaluation order.
13. Show that `&&` short-circuits with a function that prints.
14. Show that strings compare by content, not pointer.
15. Show that classes compare by reference.
16. Measure `BLOW_NO_GC=1` versus GC on an allocation-heavy program.
17. Use `size_of`/`offset_of` to predict a class layout, then verify with the
    native slice test.
18. Build a `@device` class over an embed test grant and write a register.
19. Use `ptr u32` to read a four-byte value in little-endian order.
20. Explain why `select` needs a timeout and a default case.

## 25.3 Advanced: VM and compiler

21. Add a new opcode that increments the top of the stack. Update the opcode
    table, instruction length, lowering, VM dispatch and `.neb` version.
22. Add a new optimizer pass that removes `PUSH 0; ADD`. Prove it preserves
    traps.
23. Add a `for` loop form for maps in the AOT backend, or explain why it cannot
    be typed.
24. Extend AOT payload enums to class payloads. What changes in `aot_infer`,
    `aot_match` and the generated C ownership rules?
25. Extend AOT exceptions to non-string values. How do you keep the catch type
    static, and what cleanup is required for lists/strings?
26. Add FFI to AOT: `extern` prototypes and a link step. How do you validate
    results?
27. Implement a `Shared` primitive in AOT using pthreads. Which operations are
    safe without a GC?
28. Write a channel runtime for AOT and a `select` implementation. Compare its
    semantics with the VM.
29. Add an interface dispatch test to the VM and explain the method lookup.
30. Run the suite under ASan and fix one reported issue.

## 25.4 Expert: hardware

31. Build the RP2040 image and flash it to a Pico. Blink an LED via a device
    class.
32. Configure a UART RX interrupt and echo bytes. Keep the VM out of the ISR.
33. Add a SysTick-based `millis()` to the MCU profile.
34. Add a second QEMU board port (micro:bit or MPS2). What changes in the linker
    script and UART driver?
35. Implement DMA on RP2040. What cache maintenance is required?
36. Add a fault handler that prints the fault status registers over UART.

## 25.5 Expert: language design

37. Design a `Result<T, E>` type for X. What changes in the verifier, bytecode
    and AOT?
38. Design a refinement type checker for `0 <= i < len`. Which facts can you
    prove without an SMT solver?
39. Design typed effects (`needs`/`fails`) and a test substitution model.
40. Design a capability-based MMIO layer that does not need `raw`.

## 25.6 A project

Choose one:

- a small text editor written in X (VM);
- a native CLI tool in the AOT subset;
- a Pico firmware that reads a sensor over I2C and prints over UART;
- an interpreter for a tiny language, written in X;
- a bytecode visualizer that reads `.neb` and prints instructions.

A project is finished when it has tests, documentation and a reproducible build.

## 25.7 What to remember

- Reading is not learning; change the compiler and run the tests.
- Every exercise should produce a command you can rerun.
- The best way to understand an optimization is to break it and observe.
- Hardware exercises require a board or QEMU; do not pretend a link is a run.
