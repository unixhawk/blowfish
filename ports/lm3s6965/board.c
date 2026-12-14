#include <stdint.h>

#include "board.h"

/* Stellaris LM3S6965 UART0 and NVIC. QEMU models the UART well enough for
 * polled output; the baud divisor is irrelevant to the emulator. */
#define REG(a) (*(volatile uint32_t *)(a))
#define UART0_BASE 0x4000c000u
#define UART_DR    REG(UART0_BASE + 0x000u)
#define UART_FR    REG(UART0_BASE + 0x018u)
#define UART_IBRD  REG(UART0_BASE + 0x024u)
#define UART_FBRD  REG(UART0_BASE + 0x028u)
#define UART_LCRH  REG(UART0_BASE + 0x02cu)
#define UART_CTL   REG(UART0_BASE + 0x030u)
#define NVIC_ISER  REG(0xe000e100u)
#define NVIC_ICER  REG(0xe000e180u)
#define NVIC_ICPR  REG(0xe000e280u)
#define SCB_ICSR   REG(0xe000ed04u)

#define UART_FR_TXFF (1u << 5)

static void barrier(void) { __asm__ volatile("dsb" ::: "memory"); }

static void (*irq_table[32])(void);

void board_init(void) {
    UART_IBRD = 1u;
    UART_FBRD = 0u;
    UART_LCRH = 0x60u; /* 8 bits, no parity, one stop */
    UART_CTL = (1u << 0) | (1u << 8) | (1u << 9);
    barrier();
}

void board_write(const char *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        while (UART_FR & UART_FR_TXFF) {
        }
        UART_DR = (uint8_t)data[i];
    }
}

void board_irq_install(unsigned irq, void (*fn)(void)) {
    if (irq < 32) irq_table[irq] = fn;
}

void board_irq_enable(unsigned irq) {
    if (irq >= 32) return;
    NVIC_ISER = 1u << irq;
    barrier();
}

void board_irq_disable(unsigned irq) {
    if (irq >= 32) return;
    NVIC_ICER = 1u << irq;
    barrier();
}

void IRQ_Handler(void) {
    uint32_t active = SCB_ICSR & 0x1ffu;
    if (active < 16u) {
        for (;;) {
        }
    }
    uint32_t irq = active - 16u;
    if (irq < 32u && irq_table[irq]) {
        irq_table[irq]();
    } else {
        NVIC_ICPR = 1u << irq;
    }
}
