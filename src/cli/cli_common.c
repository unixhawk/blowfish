#include "cli_common.h"

#include <stdio.h>
#include <stdlib.h>

char *cli_read_file(const char *path, size_t *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) != 0) {
        fclose(f);
        return NULL;
    }
    long n = ftell(f);
    if (n < 0) {
        fclose(f);
        return NULL;
    }
    rewind(f);

    char *buf = (char *)malloc((size_t)n + 1);
    if (!buf) {
        fclose(f);
        return NULL;
    }
    size_t got = fread(buf, 1, (size_t)n, f);
    fclose(f);
    buf[got] = '\0';
    *out_len = got;
    return buf;
}

void cli_print_escaped(const char *s, size_t n) {
    for (size_t i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        switch (c) {
        case '\\':
            fputs("\\\\", stdout);
            break;
        case '\n':
            fputs("\\n", stdout);
            break;
        case '\t':
            fputs("\\t", stdout);
            break;
        case '\r':
            fputs("\\r", stdout);
            break;
        default:
            if (c >= 0x20 && c < 0x7f) {
                putchar(c);
            } else {
                printf("\\x%02x", c);
            }
        }
    }
}

static void file_sink(void *user, const char *data, size_t len) {
    fwrite(data, 1, len, (FILE *)user);
}

void cli_vm_sink(VM *vm, FILE *out) {
    vm->out.fn = file_sink;
    vm->out.user = out;
    vm->err.fn = file_sink;
    vm->err.user = stderr;
}

void cli_print_diags(const char *path, DiagList *diags) {
    for (size_t i = 0; i < diags->count; i++) {
        BlowDiagnostic *d = &diags->items[i];
        const char *sev = d->severity == BLOW_SEV_ERROR
                              ? "error"
                              : (d->severity == BLOW_SEV_WARNING ? "warning"
                                                                 : "note");
        fprintf(stderr, "%s:%u:%u: %s[%s]: %s\n", path, d->primary.line,
                d->primary.col, sev, d->code ? d->code : "?", d->message);
        if (d->has_help) {
            fprintf(stderr, "  help: %s\n", d->help);
        }
    }
}
