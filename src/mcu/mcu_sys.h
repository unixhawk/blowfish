#ifndef BLOW_MCU_SYS_H
#define BLOW_MCU_SYS_H

#include <stddef.h>

long mcu_sys_open(const char *path);
long mcu_sys_read(int fd, void *buf, size_t len);
long mcu_sys_write(int fd, const void *buf, size_t len);
long mcu_sys_close(int fd);
void mcu_sys_exit(int code);

#endif /* BLOW_MCU_SYS_H */
