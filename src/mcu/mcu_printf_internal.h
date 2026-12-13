#ifndef BLOW_MCU_PRINTF_INTERNAL_H
#define BLOW_MCU_PRINTF_INTERNAL_H

#include <stddef.h>
#include <stdint.h>

typedef struct {
    char  *buf;
    size_t cap;
    size_t n;
} MOut;

void mcu_out_put(MOut *o, char c);
void mcu_out_puts(MOut *o, const char *s, size_t len);
void mcu_out_cstr(MOut *o, const char *s);
void mcu_out_uint(MOut *o, uint64_t v, int base, int upper);
void mcu_put_double(MOut *o, double v);

#endif /* BLOW_MCU_PRINTF_INTERNAL_H */
