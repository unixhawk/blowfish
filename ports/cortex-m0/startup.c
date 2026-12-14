#include <stdint.h>

extern uint32_t _sidata, _sdata, _edata, _sbss, _ebss, _estack;
int main(void);

void Reset_Handler(void);
void Default_Handler(void);
void IRQ_Handler(void);

#define H (uintptr_t)Default_Handler

/* 16 Cortex-M system vectors plus 32 IRQ slots. Unused entries trap. */
__attribute__((section(".vectors"), used))
const uintptr_t vectors[48] = {
    (uintptr_t)&_estack, (uintptr_t)Reset_Handler,
    H, H, H, H, H, H, H, H, H, H, H, H, H, H,
    (uintptr_t)IRQ_Handler, (uintptr_t)IRQ_Handler, (uintptr_t)IRQ_Handler,
    (uintptr_t)IRQ_Handler, (uintptr_t)IRQ_Handler, (uintptr_t)IRQ_Handler,
    (uintptr_t)IRQ_Handler, (uintptr_t)IRQ_Handler, (uintptr_t)IRQ_Handler,
    (uintptr_t)IRQ_Handler, (uintptr_t)IRQ_Handler, (uintptr_t)IRQ_Handler,
    (uintptr_t)IRQ_Handler, (uintptr_t)IRQ_Handler, (uintptr_t)IRQ_Handler,
    (uintptr_t)IRQ_Handler, (uintptr_t)IRQ_Handler, (uintptr_t)IRQ_Handler,
    (uintptr_t)IRQ_Handler, (uintptr_t)IRQ_Handler, (uintptr_t)IRQ_Handler,
    (uintptr_t)IRQ_Handler, (uintptr_t)IRQ_Handler, (uintptr_t)IRQ_Handler,
    (uintptr_t)IRQ_Handler, (uintptr_t)IRQ_Handler, (uintptr_t)IRQ_Handler,
    (uintptr_t)IRQ_Handler, (uintptr_t)IRQ_Handler, (uintptr_t)IRQ_Handler,
    (uintptr_t)IRQ_Handler, (uintptr_t)IRQ_Handler
};

void Reset_Handler(void) {
    uint32_t *src = &_sidata;
    uint32_t *dst = &_sdata;
    while (dst < &_edata) *dst++ = *src++;
    for (dst = &_sbss; dst < &_ebss; ) *dst++ = 0;
    (void)main();
    for (;;) {
    }
}

void Default_Handler(void) {
    for (;;) {
    }
}
