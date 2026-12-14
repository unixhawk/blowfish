#ifndef BLOW_BOARD_H
#define BLOW_BOARD_H

#include <stddef.h>

/* Minimal board surface used by the Cortex-M port. */
void board_init(void);
void board_write(const char *data, size_t len);

/* Cortex-M0+ IRQ hooks. irq is the peripheral interrupt number (0..31). */
void board_irq_install(unsigned irq, void (*fn)(void));
void board_irq_enable(unsigned irq);
void board_irq_disable(unsigned irq);

#endif /* BLOW_BOARD_H */
