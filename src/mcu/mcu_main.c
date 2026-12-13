#include <stddef.h>
#include <stdint.h>

#include "blow_mcu.h"
#include "mcu_sys.h"

size_t strlen(const char *s);

static uint8_t neb[1024u * 1024u];

static void sink(void *user, const char *data, size_t len) {
    (void)user;
    mcu_sys_write(1, data, len);
}

static void fail(const char *msg) {
    mcu_sys_write(2, msg, strlen(msg));
    mcu_sys_write(2, "\n", 1);
}

void mcu_entry(long *sp) {
    int argc = (int)sp[0];
    if (argc != 2) {
        fail("usage: blow-mcu <file.neb>");
        mcu_sys_exit(2);
    }
    const char *path = (const char *)sp[2];
    long fd = mcu_sys_open(path);
    if (fd < 0) {
        fail("cannot open input");
        mcu_sys_exit(2);
    }
    size_t used = 0;
    for (;;) {
        if (used == sizeof(neb)) {
            uint8_t extra = 0;
            long n = mcu_sys_read((int)fd, &extra, 1);
            if (n < 0) {
                mcu_sys_close((int)fd);
                fail("cannot read input");
                mcu_sys_exit(2);
            }
            if (n > 0) {
                mcu_sys_close((int)fd);
                fail("input too large (max 1 MiB)");
                mcu_sys_exit(2);
            }
            break;
        }
        long n = mcu_sys_read((int)fd, neb + used, sizeof(neb) - used);
        if (n < 0) {
            mcu_sys_close((int)fd);
            fail("cannot read input");
            mcu_sys_exit(2);
        }
        if (n == 0) {
            break;
        }
        used += (size_t)n;
    }
    mcu_sys_close((int)fd);
    if (used == 0) {
        fail("cannot read input");
        mcu_sys_exit(2);
    }

    BlowMcuConfig cfg = {sink, NULL, 0};
    char err[128];
    BlowMcuStatus st = blow_mcu_run(neb, used, &cfg, err, sizeof(err));
    if (st != BLOW_MCU_OK) {
        mcu_sys_write(2, "mcu: ", 5);
        fail(err);
        mcu_sys_exit(1);
    }
    mcu_sys_exit(0);
}
