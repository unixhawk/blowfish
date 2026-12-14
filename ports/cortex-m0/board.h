#ifndef BLOW_BOARD_H
#define BLOW_BOARD_H

#include <stddef.h>

/* Minimal board surface used by the Cortex-M port. */
void board_init(void);
void board_write(const char *data, size_t len);

#endif /* BLOW_BOARD_H */
