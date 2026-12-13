#ifndef BLOW_MCU_H
#define BLOW_MCU_H

#include <stddef.h>
#include <stdint.h>

/* Portable core profile: bytecode comes from memory and output goes to a
 * host callback. Tasks, threads, channels, Shared, atomics and native code are
 * not part of this profile. The reference image is freestanding on x86-64
 * Linux: static allocator, tiny formatter and syscall I/O for read/write. */
typedef struct {
    void (*write)(void *user, const char *data, size_t len);
    void *user;
    size_t max_bytes; /* 0 = unlimited */
} BlowMcuConfig;

typedef enum {
    BLOW_MCU_OK = 0,
    BLOW_MCU_LOAD,
    BLOW_MCU_RUNTIME
} BlowMcuStatus;

BlowMcuStatus blow_mcu_run(const uint8_t *neb, size_t len,
                           const BlowMcuConfig *cfg, char *err,
                           size_t errcap);

#endif /* BLOW_MCU_H */
