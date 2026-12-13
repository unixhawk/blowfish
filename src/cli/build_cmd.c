#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "cli.h"
#include "cli_common.h"
#include "cli_compile.h"
#include "native_bridge.h"
#include "native_cc.h"
#include "neb.h"

static char *dup_str(const char *s) {
    size_t n = strlen(s) + 1;
    char *p = (char *)malloc(n);
    if (p) {
        memcpy(p, s, n);
    }
    return p;
}

static char *with_suffix(const char *out, const char *suffix) {
    size_t n = strlen(out);
    size_t base = n;
    if (n > 4 && strcmp(out + n - 4, ".neb") == 0) {
        base = n - 4;
    }
    size_t slen = strlen(suffix);
    char *p = (char *)malloc(base + slen + 1);
    if (!p) {
        return NULL;
    }
    memcpy(p, out, base);
    memcpy(p + base, suffix, slen + 1);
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

static bool write_text(const char *path, const char *data, size_t len) {
    FILE *f = fopen(path, "wb");
    if (!f) {
        fprintf(stderr, "blow: cannot write %s\n", path);
        return false;
    }
    size_t n = fwrite(data, 1, len, f);
    fclose(f);
    if (n != len) {
        fprintf(stderr, "blow: short write to %s\n", path);
        return false;
    }
    printf("blow: wrote %s\n", path);
    return true;
}

int cli_build(const char *in, const char *out_arg, bool link) {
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
        char *nc = NULL;
        if (c.native_c) {
            nc = with_suffix(out, ".native.c");
            ok = nc && write_text(nc, c.native_c, c.native_len);
        }
        if (ok && link && nc) {
            char berr[160];
            char *bridge = NULL;
            size_t blen = 0;
            char *bc = with_suffix(out, ".native.bridge.c");
            if (!cli_bridge_generate(&c.ast, c.program, &bridge, &blen,
                                     berr, sizeof(berr))) {
                fprintf(stderr, "blow: %s\n", berr);
                ok = false;
            } else if (!bc) {
                ok = false;
            } else {
                const char *base = strrchr(nc, '/');
                base = base ? base + 1 : nc;
                size_t need = blen + strlen(base) + 32;
                char *combined = (char *)malloc(need);
                if (!combined) {
                    ok = false;
                } else {
                    snprintf(combined, need, "#include \"%s\"\n%s", base,
                             bridge);
                    ok = write_text(bc, combined, strlen(combined));
                    free(combined);
                    if (ok) {
                        char *cc_log = NULL;
                        char *so = with_suffix(out, ".native.so");
                        ok = so && cli_native_link(so, bc, &cc_log);
                        if (ok) {
                            printf("blow: wrote %s\n", so);
                        }
                        free(so);
                        if (!ok) {
                            bool mapped = cli_native_diag(
                                &c.ast, c.program, &c.diags,
                                cc_log ? cc_log : "");
                            cli_print_diags(in, &c.diags);
                            if (!mapped) {
                                fputs("blow: native build failed\n", stderr);
                                if (cc_log) {
                                    fputs(cc_log, stderr);
                                }
                            }
                        }
                        free(cc_log);
                    }
                }
            }
            free(bridge);
            free(bc);
        }
        free(nc);
    }

    free(out);
    cli_compiled_free(&c);
    return ok ? 0 : 1;
}
