#include <stdint.h>

#include "board.h"

/* RP2040 register blocks. See the RP2040 datasheet, sections 2.14-2.19. */
#define REG(a) (*(volatile uint32_t *)(a))
#define RESETS_BASE   0x4000c000u
#define XOSC_BASE     0x40024000u
#define PLL_SYS_BASE  0x40028000u
#define CLOCKS_BASE   0x40008000u
#define IO_BANK0_BASE 0x40014000u
#define UART0_BASE    0x40034000u

#define RESETS_RESET_CLR   REG(RESETS_BASE + 0x3000u)
#define XOSC_CTRL          REG(XOSC_BASE + 0x00u)
#define XOSC_STATUS        REG(XOSC_BASE + 0x04u)
#define XOSC_STARTUP       REG(XOSC_BASE + 0x0cu)
#define PLL_CS             REG(PLL_SYS_BASE + 0x00u)
#define PLL_PWR            REG(PLL_SYS_BASE + 0x04u)
#define PLL_FBDIV          REG(PLL_SYS_BASE + 0x08u)
#define PLL_PRIM           REG(PLL_SYS_BASE + 0x0cu)
#define CLK_SYS_CTRL       REG(CLOCKS_BASE + 0x30u)
#define CLK_SYS_DIV        REG(CLOCKS_BASE + 0x34u)
#define CLK_SYS_SELECTED   REG(CLOCKS_BASE + 0x38u)
#define CLK_PERI_CTRL      REG(CLOCKS_BASE + 0x48u)
#define CLK_PERI_DIV       REG(CLOCKS_BASE + 0x4cu)
#define CLK_PERI_SELECTED  REG(CLOCKS_BASE + 0x50u)
#define GPIO0_CTRL         REG(IO_BANK0_BASE + 0x04u)
#define GPIO1_CTRL         REG(IO_BANK0_BASE + 0x0cu)

#define UART_DR    REG(UART0_BASE + 0x00u)
#define UART_FR    REG(UART0_BASE + 0x18u)
#define UART_IBRD  REG(UART0_BASE + 0x24u)
#define UART_FBRD  REG(UART0_BASE + 0x28u)
#define UART_LCR_H REG(UART0_BASE + 0x2cu)
#define UART_CR    REG(UART0_BASE + 0x30u)
#define NVIC_ISER  REG(0xe000e100u)
#define NVIC_ICER  REG(0xe000e180u)
#define NVIC_ICPR  REG(0xe000e280u)
#define SCB_ICSR   REG(0xe000ed04u)

#define RESET_PLL_SYS (1u << 14)
#define RESET_UART0   (1u << 22)
#define UART_FR_TXFF  (1u << 5)
#define CPU_HZ        125000000u
#define UART_BAUD     115200u

static void barrier(void) {
    __asm__ volatile("dsb" ::: "memory");
}

/* 12 MHz crystal -> 125 MHz clk_sys, clk_peri from PLL_SYS. */
static void clock_init(void) {
    RESETS_RESET_CLR = RESET_PLL_SYS;
    XOSC_STARTUP = 0xc4u;
    XOSC_CTRL = 0xaa0u; /* enable, 1-15 MHz range */
    while (!(XOSC_STATUS & (1u << 31))) {
    }
    PLL_CS = 1u;        /* REFDIV */
    PLL_FBDIV = 125u;   /* 12 MHz * 125 / (6 * 2) = 125 MHz */
    PLL_PWR = 0x1du;
    while (!(PLL_CS & (1u << 31))) {
    }
    PLL_PRIM = (6u << 16) | (2u << 12);
    CLK_SYS_CTRL = 0u;  /* aux source = PLL_SYS */
    CLK_SYS_DIV = 0x1000u;
    while (!(CLK_SYS_SELECTED & 1u)) {
    }
    CLK_PERI_CTRL = 0u;
    CLK_PERI_DIV = 0x1000u;
    while (!(CLK_PERI_SELECTED & 1u)) {
    }
    barrier();
}

static void uart_init(void) {
    RESETS_RESET_CLR = RESET_UART0;
    GPIO0_CTRL = 2u; /* UART0 TX */
    GPIO1_CTRL = 2u; /* UART0 RX */
    uint32_t div = (CPU_HZ * 4u + UART_BAUD / 2u) / UART_BAUD;
    UART_IBRD = div >> 6;
    UART_FBRD = div & 0x3fu;
    UART_LCR_H = 0x70u; /* 8 bits, FIFO enabled */
    UART_CR = (1u << 0) | (1u << 8) | (1u << 9);
    barrier();
}

void board_init(void) {
    clock_init();
    uart_init();
}

void board_write(const char *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        while (UART_FR & UART_FR_TXFF) {
        }
        UART_DR = (uint8_t)data[i];
    }
}

static void (*irq_table[32])(void);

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

/* All IRQ vectors point here. The active exception number selects the
 * registered handler; an unhandled interrupt is cleared to avoid a storm. */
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
