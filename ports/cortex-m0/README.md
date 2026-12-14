# Cortex-M0+ port (Raspberry Pi Pico / RP2040)

This port turns a `.neb` file into a self-contained flash image for the RP2040
(Cortex-M0+). It has no libc, no file system and no dynamic loader: the
bytecode is embedded in flash and `print` writes to UART0.

## Build

```sh
make mcu-arm
```

The target:

1. builds the host `blow` compiler;
2. compiles `MCU_ARM_SRC` (default `examples/hello.x`) to `build/mcu-arm/app.neb`;
3. embeds the bytes with `.incbin`;
4. links `build/mcu-arm/blow-mcu.elf` with `ports/cortex-m0/link.ld`.

Override the program with `MCU_ARM_SRC=path/to/program.x` or the compiler with
`ARM_CC=/path/to/arm-none-eabi-gcc`.

## Verification status

Compiled and linked on the test host with `arm-none-eabi-gcc` 13.2.1:

| Property | Value |
|---|---|
| text | 43,988 bytes |
| data | 0 bytes (bytecode is read-only flash) |
| bss | 131,216 bytes (128 KiB VM heap + statics + IRQ table) |
| vector table | `0x10000000`, initial SP `0x20040000` |
| undefined symbols | none |
| entry | `Reset_Handler` |

The image has **not been executed on hardware or in an emulator**: the test
host has no QEMU and no Pico attached. Flashing and the UART output are the
next verification step.

## Interrupts

The vector table routes all 32 peripheral IRQs to a generic dispatcher. A C
board file can install handlers and toggle NVIC lines:

```c
board_irq_install(/* irq */ 5, my_handler);
board_irq_enable(5);
```

`board_irq_disable` masks the line and `board_irq_install(irq, NULL)` restores
the default clear-pending behaviour. Handlers run on the interrupt stack and
must not enter the Blowfish VM; the VM is not reentrant and must stay outside
interrupt context.

## Board wiring

- UART0 TX on GPIO0, RX on GPIO1, 115200 8N1.
- The clock tree is configured for a 12 MHz crystal: XOSC 12 MHz ->
  PLL_SYS 125 MHz -> `clk_sys` and `clk_peri`.
- If the board uses a different crystal, change `clock_init` and `CPU_HZ` in
  `board_pico.c`.

## Limits

- Single core; the core profile excludes tasks, threads, channels, `Shared`,
  atomics and native code.
- 128 KiB VM heap in the RP2040's 256 KiB SRAM; collection is disabled, so a
  program must fit the heap.
- Output only on UART0; no input driver is installed.
- Interrupt handlers are C functions registered through `board_irq_install`;
  there is no `@interrupt` language form yet.
