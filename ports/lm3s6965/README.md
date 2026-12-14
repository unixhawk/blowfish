# LM3S6965EVB QEMU port

This port runs the freestanding VM image under QEMU's `lm3s6965evb` machine
(Cortex-M3, 256 KiB flash, 64 KiB SRAM). It exists to execute the VM, UART
output and device access on emulated hardware, not just to link them.

```sh
make mcu-qemu
timeout 3 qemu-system-arm -M lm3s6965evb -nographic \
    -kernel build/mcu-qemu/blow-mcu.elf
```

The default program is `examples/hello.x`, which prints `Hello, world!` on
UART0. The heap is 32 KiB (`BLOW_MCU_HEAP_SIZE`) to fit the 64 KiB SRAM. The
image is 38,924 bytes of text and 32,912 bytes of bss; `make test-qemu` runs
the image and checks the UART output.

QEMU must be installed on the test host (`qemu-system-arm`). The port is not
part of `make test`; it is a separate hardware-execution check.
