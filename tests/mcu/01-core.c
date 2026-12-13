#include <stdio.h>
#include <stdlib.h>

#include "blow_mcu.h"

static void sink(void *user, const char *data, size_t len) {
    fwrite(data, 1, len, (FILE *)user);
}

int main(int argc, char **argv) {
    if (argc != 2) {
        return 2;
    }
    FILE *f = fopen(argv[1], "rb");
    if (!f) {
        return 2;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return 2;
    }
    long n = ftell(f);
    if (n < 0) {
        fclose(f);
        return 2;
    }
    rewind(f);
    uint8_t *buf = (uint8_t *)malloc((size_t)n ? (size_t)n : 1);
    if (!buf || fread(buf, 1, (size_t)n, f) != (size_t)n) {
        fclose(f);
        free(buf);
        return 2;
    }
    fclose(f);

    BlowMcuConfig cfg = {sink, stdout, 0};
    char err[128];
    BlowMcuStatus st = blow_mcu_run(buf, (size_t)n, &cfg, err, sizeof(err));
    free(buf);
    if (st != BLOW_MCU_OK) {
        fprintf(stderr, "mcu: %s\n", err);
        return 1;
    }
    return 0;
}
