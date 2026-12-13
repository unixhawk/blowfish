#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cli.h"
#include "cli_compile.h"
#include "neb.h"

static char *dup_str(const char *s) {
    size_t n = strlen(s) + 1;
    char *p = (char *)malloc(n);
    if (p) {
        memcpy(p, s, n);
    }
    return p;
}

static char *default_out(const char *in) {
    size_t n = strlen(in);
    char *out = (char *)malloc(n + 5);
    if (!out) {
        return NULL;
    }
    memcpy(out, in, n + 1);
    if (n > 2 && out[n - 2] == '.' && out[n - 1] == 'x') {
        memcpy(out + n - 2, ".neb", 5);
    } else {
        memcpy(out + n, ".neb", 5);
    }
    return out;
}

static char *native_out(const char *out) {
    size_t n = strlen(out);
    size_t base = n;
    if (n > 4 && strcmp(out + n - 4, ".neb") == 0) {
        base = n - 4;
    }
    const char *suffix = ".native.c";
    size_t slen = strlen(suffix);
    char *p = (char *)malloc(base + slen + 1);
    if (!p) {
        return NULL;
    }
    memcpy(p, out, base);
    memcpy(p + base, suffix, slen + 1);
    return p;
}

static bool write_native(const char *out, const CliCompiled *c) {
    char *path = native_out(out);
    if (!path) {
        return false;
    }
    FILE *f = fopen(path, "wb");
    if (!f) {
        fprintf(stderr, "blow: cannot write %s\n", path);
        free(path);
        return false;
    }
    size_t n = fwrite(c->native_c, 1, c->native_len, f);
    fclose(f);
    if (n != c->native_len) {
        fprintf(stderr, "blow: short write to %s\n", path);
        free(path);
        return false;
    }
    printf("blow: wrote %s\n", path);
    free(path);
    return true;
}

int cli_build(const char *in, const char *out_arg) {
    CliCompiled c;
    int st = cli_compile(in, &c);
    if (st) {
        return st;
    }

    char *out = out_arg ? dup_str(out_arg) : default_out(in);
    if (!out) {
        fputs("blow: out of memory\n", stderr);
        cli_compiled_free(&c);
        return 1;
    }

    char err[256];
    bool ok = neb_write(&c.prog, out, err, sizeof(err));
    if (!ok) {
        fprintf(stderr, "blow: %s: %s\n", out, err);
    } else {
        printf("blow: wrote %s\n", out);
        if (c.native_c && !write_native(out, &c)) {
            ok = false;
        }
    }

    free(out);
    cli_compiled_free(&c);
    return ok ? 0 : 1;
}
