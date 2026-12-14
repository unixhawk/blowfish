#include <stddef.h>
#include <stdint.h>

#include "blow_mcu.h"
#include "board.h"

extern const uint8_t blow_neb[];
extern const uint8_t blow_neb_end[];

static void sink(void *user, const char *data, size_t len) {
    (void)user;
    board_write(data, len);
}

int main(void) {
    board_init();
    BlowMcuConfig cfg = {sink, NULL, 128u * 1024u};
    char err[64];
    size_t len = (size_t)(blow_neb_end - blow_neb);
    BlowMcuStatus st = blow_mcu_run(blow_neb, len, &cfg, err, sizeof err);
    if (st != BLOW_MCU_OK) {
        board_write("mcu: ", 5);
        board_write(err, sizeof err);
        board_write("\n", 1);
        return 1;
    }
    board_write("\n", 1);
    for (;;) {
    }
}
