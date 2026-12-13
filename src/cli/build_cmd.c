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
    }

    free(out);
    cli_compiled_free(&c);
    return ok ? 0 : 1;
}
