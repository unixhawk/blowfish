# 21. Operating systems and X

X is not an operating system. It is a language, a VM and a hardware port. That
makes it a candidate for building an OS, but the OS is a separate project with
its own principles.

This chapter explains what an OS needs from a language, what X already provides,
and what would have to be added.

## 21.1 What an OS needs

- **boot:** reset vector, startup code, linker script, memory map;
- **memory:** physical allocator, virtual memory, page tables;
- **execution:** threads/tasks, context switching, scheduling;
- **interrupts:** vector table, ISR entry/exit, priorities;
- **devices:** MMIO, DMA, timers, UART, storage, network;
- **system calls:** a stable user/kernel boundary;
- **protection:** privilege levels, capabilities, address-space isolation;
- **time:** monotonic clock, timers, deadlines;
- **persistence:** file system or object store;
- **debugging:** panic, serial console, tracing.

A language can help with all of these, but it cannot replace the design.

## 21.2 What X provides

- fixed-width integers, pointers, slices, grants;
- `@device` MMIO and typed pointers;
- a freestanding VM with bytecode in flash;
- no-GC deterministic memory;
- Cortex-M0+/M3 startup, linker scripts and UART;
- IRQ dispatch and NVIC hooks;
- native C FFI for drivers;
- a test host with QEMU.

## 21.3 What X lacks for a real OS

- a kernel/user split and privilege model;
- virtual memory management;
- a scheduler suitable for kernel threads;
- DMA/cache-coherency abstractions;
- a capability system for devices;
- a stable syscall ABI;
- a file system or object store;
- SMP support;
- a real board port (RP2040 is linked, not run);
- a bootloader and image format;
- a panic/fault recovery story.

## 21.4 Possible OS principles

“Another principle” could mean:

- **microkernel:** minimal kernel, drivers in user space, message passing;
- **unikernel:** one address space, one application, no syscalls;
- **exokernel:** kernel multiplexes hardware, libraries manage policy;
- **capability-based:** authority is an unforgeable token;
- **persistent:** memory/storage is a durable object graph;
- **actor-based:** everything is a process with a mailbox;
- **reactive/dataflow:** the system reacts to events.

The language should follow the principle, not the other way around. A
capability-based OS needs a capability type and a syscall ABI; an actor OS needs
mailboxes and scheduling.

## 21.5 A minimal boot path

1. reset handler sets the stack;
2. copy `.data`, zero `.bss`;
3. initialize clocks and UART;
4. initialize the heap/arena;
5. load or locate the bytecode;
6. start the VM;
7. enter the scheduler or event loop.

X’s MCU `main` does steps 1–6; a real OS adds memory protection, drivers and
user processes.

## 21.6 Isolation models

- **Single address space:** simplest, no protection; suitable for unikernel.
- **Processes with page tables:** hardware isolation, context switches, TLB
  costs.
- **Capabilities:** access is a token, not a global address; can be implemented
  over processes or in a single address space with checked pointers.
- **Language isolation:** a VM sandbox, slower but portable.

X’s VM is a language-level sandbox, not a hardware one. An OS built on X could
use the VM for untrusted code and native code for the kernel.

## 21.7 Drivers

A driver needs:

- MMIO register access (`@device`);
- interrupts (`board_irq_install`);
- DMA buffers (grants/slices);
- volatile ordering and barriers;
- error handling and recovery.

X’s device classes and typed pointers cover the register side. DMA and barriers
need more work: cache maintenance, physical addresses, and a memory model for
device-visible writes.

## 21.8 What an OS book would add

If X grows an OS project, the book would need chapters on:

- boot and linker scripts;
- physical/virtual memory;
- context switching;
- interrupt latency;
- device trees and discovery;
- file systems;
- networking;
- security and capabilities;
- SMP and locking;
- debugging on hardware.

That is a second book, not a chapter.

## 21.9 What to remember

- X is a language/runtime, not an OS.
- An OS needs memory protection, scheduling, drivers, syscalls and persistence.
- X provides MMIO, IRQ hooks, no-GC and a freestanding VM.
- The OS principle decides the language features, not the reverse.
- A real board port and a bootloader are still missing.

Next: [security and trust boundaries](22-security.md).
