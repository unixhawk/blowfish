#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "native_cc.h"

static char *read_all(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        return NULL;
    }
    size_t cap = 8192;
    size_t n = 0;
    char *buf = (char *)malloc(cap);
    while (buf) {
        if (n + 4096 + 1 > cap) {
            cap *= 2;
            char *p = (char *)realloc(buf, cap);
            if (!p) {
                free(buf);
                fclose(f);
                return NULL;
            }
            buf = p;
        }
        size_t r = fread(buf + n, 1, cap - n - 1, f);
        n += r;
        if (r == 0) {
            break;
        }
    }
    fclose(f);
    if (buf) {
        buf[n] = '\0';
    }
    return buf;
}

bool cli_native_link(const char *so_path, const char *bridge,
                     char **log_out) {
    *log_out = NULL;
    const char *cc = getenv("BLOW_CC");
    if (!cc || !*cc) {
        cc = "cc";
    }
    char tmp[] = "/tmp/blow-cc-XXXXXX";
    int fd = mkstemp(tmp);
    if (fd < 0) {
        fprintf(stderr, "blow: cannot create temporary file\n");
        return false;
    }
    close(fd);
    char cmd[1400];
    int n = snprintf(cmd, sizeof(cmd),
                     "'%s' -shared -fPIC -O2 -Wl,--no-undefined -o '%s' "
                     "'%s' -lm > '%s' 2>&1", cc, so_path, bridge, tmp);
    if (n < 0 || (size_t)n >= sizeof(cmd)) {
        fprintf(stderr, "blow: native link command too long\n");
        unlink(tmp);
        return false;
    }
    int st = system(cmd);
    *log_out = read_all(tmp);
    unlink(tmp);
    return st == 0;
}
