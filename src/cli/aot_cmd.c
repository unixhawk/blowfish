#define _POSIX_C_SOURCE 200809L

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "aot.h"
#include "cli.h"
#include "cli_common.h"
#include "cli_compile.h"
#include "native_cc.h"

static bool emit_file(const char *in, FILE *f, CliCompiled *c) {
    bool ok = aot_emit(&c->ast, c->program, f, &c->diags);
    cli_print_diags(in, &c->diags);
    return ok;
}

int cli_aot(const char *in, const char *out, bool exe) {
    CliCompiled c;
    int st = cli_compile(in, &c);
    if (st) {
        cli_print_diags(in, &c.diags);
        cli_compiled_free(&c);
        return 1;
    }
    if (!exe) {
        FILE *f = fopen(out, "wb");
        if (!f) {
            fprintf(stderr, "blow: cannot write %s\n", out);
            cli_compiled_free(&c);
            return 1;
        }
        bool ok = emit_file(in, f, &c);
        fclose(f);
        cli_compiled_free(&c);
        if (!ok) return 1;
        printf("blow: wrote %s\n", out);
        return 0;
    }
    char tmp[] = "/tmp/x-aot-XXXXXX";
    int fd = mkstemp(tmp);
    if (fd < 0) {
        cli_compiled_free(&c);
        return 1;
    }
    FILE *f = fdopen(fd, "wb");
    bool ok = f && emit_file(in, f, &c);
    if (f) fclose(f);
    cli_compiled_free(&c);
    if (!ok) {
        unlink(tmp);
        return 1;
    }
    char *log = NULL;
    bool linked = cli_native_exe(tmp, out, &log);
    if (log) {
        if (!linked) fputs(log, stderr);
        free(log);
    }
    unlink(tmp);
    if (!linked) {
        fprintf(stderr, "blow: native compile failed\n");
        return 1;
    }
    printf("blow: wrote native %s\n", out);
    return 0;
}
