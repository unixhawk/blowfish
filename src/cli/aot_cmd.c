#include <stdbool.h>
#include <stdio.h>

#include "aot.h"
#include "cli.h"
#include "cli_common.h"
#include "cli_compile.h"

int cli_aot(const char *in, const char *out) {
    CliCompiled c;
    int st = cli_compile(in, &c);
    if (st) {
        cli_print_diags(in, &c.diags);
        cli_compiled_free(&c);
        return 1;
    }
    FILE *f = fopen(out, "wb");
    if (!f) {
        fprintf(stderr, "blow: cannot write %s\n", out);
        cli_compiled_free(&c);
        return 1;
    }
    bool ok = aot_emit(&c.ast, c.program, f, &c.diags);
    fclose(f);
    cli_print_diags(in, &c.diags);
    cli_compiled_free(&c);
    if (!ok) {
        return 1;
    }
    printf("blow: wrote %s\n", out);
    return 0;
}
