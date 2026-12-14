# 16. Bare metal: MCU, MMIO, interrupts

X can run where there is no operating system: on a Cortex-M0+ with flash, SRAM,
UART and interrupts. This chapter explains the freestanding profile, the board
ports, memory-mapped I/O, interrupt dispatch and what has actually been
executed.

## 16.1 The core profile

The core profile excludes:

- pthreads and OS threads;
- channels, `Shared`, atoms;
- tasks and the scheduler;
- native code;
- a file system.

It includes:

- the bytecode loader;
- the VM core;
- GC (disabled by default in the no-GC profile);
- a static allocator;
- a tiny formatter;
- a board output sink.

Bytecode is embedded in flash as a byte array. There is no loader that reads a
file; the startup code passes a pointer and a length.

## 16.2 Cortex-M0+ / RP2040 port

`ports/cortex-m0/` contains:

- `link.ld` — flash at `0x10000000`, RAM at `0x20000000`;
- `startup.c` — vector table, reset handler, `.data` copy, `.bss` zeroing;
- `board_pico.c` — 12 MHz crystal → PLL 125 MHz, UART0 on GPIO0/1, NVIC IRQs;
- `main.c` — calls `blow_mcu_run` with the embedded bytecode;
- `port.c` — allocator, memcpy/memset/strlen, abort;
- `include/` — minimal libc headers for a freestanding build.

The image is linked with `arm-none-eabi-gcc`, `-nostdlib`, `-mcpu=cortex-m0plus`,
`-mthumb`, `-lgcc`.

### Memory

- text ~44 KiB;
- bss ~128 KiB (VM heap + statics + IRQ table);
- RP2040 has 264 KiB SRAM.

The heap size is a compile-time macro (`BLOW_MCU_HEAP_SIZE`). Collection is
disabled.

## 16.3 LM3S6965 QEMU port

`ports/lm3s6965/` targets QEMU’s `lm3s6965evb` machine (Cortex-M3, 256 KiB flash,
64 KiB SRAM).

- flash at `0x00000000`;
- UART0 at `0x4000C000`;
- NVIC at `0xE000E100`;
- heap 32 KiB.

Build and run:

```sh
make mcu-qemu
timeout 3 qemu-system-arm -M lm3s6965evb -nographic \
    -kernel build/mcu-qemu/blow-mcu.elf
```

Expected output:

```
Hello, world!
```

`make test-qemu` automates the check. This is the first end-to-end execution of
the VM on emulated hardware: source → bytecode → freestanding VM → UART.

## 16.4 Memory-mapped I/O

A device register is memory with side effects. `@device` classes map fields to
offsets:

```x
@device class Uart {
    dr: u32
    fr: u32
}

raw {
    val u = Uart(0x40034000)
    u.dr = 65
    while (u.fr & (1 << 5)) != 0 {}
}
```

- construction from a raw address is allowed only in `raw`;
- every field access is a load/store, never cached;
- nested device fields become sub-views;
- the VM does not reorder accesses.

The same pattern works over a grant created by the host, which is safer than a
raw address.

## 16.5 Typed pointers

`ptr u32` reads/writes four bytes; `p + 1` advances four bytes. Byte pointers
keep the old byte semantics. This lets a driver walk a register block without
manual index math.

```x
raw {
    val p = grant("regs") as ptr u32
    p.write(0x11223344)
    print(p.read())
}
```

## 16.6 Interrupts

The Cortex-M vector table routes all 32 peripheral IRQs to a generic dispatcher.
Board C code registers handlers:

```c
board_irq_install(5, my_handler);
board_irq_enable(5);
```

`board_irq_disable` masks the line; a null handler clears pending.

Handlers run on the interrupt stack and must not enter the VM. The VM is not
reentrant, uses a heap and a GC; using it from an ISR is unsafe. This is a
deliberate boundary, not a missing feature.

## 16.7 Startup and linker

The reset handler:

1. copies `.data` from flash to RAM;
2. zeroes `.bss`;
3. calls `main`;
4. loops forever.

The linker script places the vector table first in flash. The initial stack
pointer is the top of RAM. The ELF entry point is `Reset_Handler` with the Thumb
bit set.

QEMU’s `-kernel` loads the ELF at its physical addresses.

## 16.8 What has been verified

- Cortex-M0+ image compiles and links; vector table at `0x10000000`; no
  undefined symbols.
- LM3S6965 image runs under QEMU and prints on UART.
- IRQ dispatch compiles; no interrupt has been triggered in a test yet.
- RP2040 has not been run on a real board.

The book distinguishes “compiles” from “runs”. Both matter, but they are not the
same claim.

## 16.9 Memory safety on MCU

- no GC by default; the heap is bounded;
- `VM` has a static arena;
- a limit abort is deterministic;
- raw addresses require `raw`;
- device fields are volatile;
- interrupts must not touch the VM.

A production firmware would add watchdog handling, fault handlers and a panic
path. X has an `abort` loop and a minimal error sink.

## 16.10 What to remember

- The core profile is a freestanding VM with bytecode in flash.
- Cortex-M0+ and LM3S6965 ports exist; the latter runs under QEMU.
- `@device` and typed pointers expose MMIO safely.
- IRQ handlers are C and must not enter the VM.
- No-GC gives deterministic memory.
- Compiling and running are different milestones.

Next: [tooling and the command line](17-x-tooling.md).
