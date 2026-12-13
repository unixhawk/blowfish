#include "embed_internal.h"

#include <stdlib.h>
#include <string.h>

#include "cli_compile.h"
#include "diag.h"
#include "vm.h"

static void clear_error(BlowfishVM *vm) {
    free(vm->code);
    free(vm->message);
    free(vm->hint);
    free(vm->chunk);
    vm->code = NULL;
    vm->message = NULL;
    vm->hint = NULL;
    vm->chunk = NULL;
    memset(&vm->err, 0, sizeof(vm->err));
}

static void embed_sink(void *user, const char *data, size_t len) {
    fwrite(data, 1, len, (FILE *)user);
}

static char *dup_str(const char *s) {
    if (!s) {
        return NULL;
    }
    size_t n = strlen(s) + 1;
    char *p = (char *)malloc(n);
    if (p) {
        memcpy(p, s, n);
    }
    return p;
}

static BlowfishStatus set_error(BlowfishVM *vm, const char *code,
                                const char *message, const char *chunk,
                                BlowfishSpan span, BlowfishStatus status) {
    clear_error(vm);
    vm->code = dup_str(code);
    vm->message = dup_str(message);
    vm->chunk = dup_str(chunk);
    vm->err.code = vm->code;
    vm->err.message = vm->message;
    vm->err.chunk = vm->chunk;
    vm->err.hint = NULL;
    vm->err.span = span;
    return status;
}

BlowfishVM *blow_vm_new(const BlowfishConfig *cfg) {
    BlowfishVM *vm = (BlowfishVM *)calloc(1, sizeof(BlowfishVM));
    if (!vm) {
        return NULL;
    }
    if (cfg) {
        vm->cfg = *cfg;
    }
    if (!vm->cfg.out) {
        vm->cfg.out = stdout;
    }
    return vm;
}

void blow_vm_free(BlowfishVM *vm) {
    if (!vm) {
        return;
    }
    for (size_t i = 0; i < vm->gcount; i++) {
        free(vm->grants[i].name);
    }
    free(vm->grants);
    for (size_t i = 0; i < vm->hcount; i++) {
        free((char *)vm->hosts[i].name);
    }
    free(vm->hosts);
    clear_error(vm);
    free(vm);
}



BlowfishStatus blow_run_source(BlowfishVM *vm, const char *src, size_t len,
                               const char *name) {
    if (!vm || !src) {
        return BLOW_ERR_HOST;
    }
    const char *file = name ? name : "<source>";

    const char **hnames = NULL;
    uint32_t *harities = NULL;
    if (vm->hcount) {
        hnames = (const char **)malloc(vm->hcount * sizeof(char *));
        harities = (uint32_t *)malloc(vm->hcount * sizeof(uint32_t));
        if (!hnames || !harities) {
            free(hnames);
            free(harities);
            return BLOW_ERR_NOMEM;
        }
        for (size_t i = 0; i < vm->hcount; i++) {
            hnames[i] = vm->hosts[i].name;
            harities[i] = vm->hosts[i].arity;
        }
    }

    CliCompiled compiled;
    int st = cli_compile_buffer_hosts(file, src, len, hnames, harities,
                                      vm->hcount, &compiled);
    free(hnames);
    free(harities);
    if (st != 0) {
        BlowfishStatus status = st == 2 ? BLOW_ERR_NOMEM : BLOW_ERR_VERIFY;
        if (compiled.diags.count > 0) {
            BlowDiagnostic *d = &compiled.diags.items[0];
            BlowfishSpan span = d->primary;
            status = set_error(vm, d->code ? d->code : "E0000", d->message,
                               file, span, status);
        } else {
            status = set_error(vm, "E0000", "compilation failed", file,
                               (BlowfishSpan){0}, status);
        }
        cli_compiled_free(&compiled);
        return status;
    }

    VM machine;
    vm_init(&machine, &compiled.prog);
    if (vm->cfg.max_bytes) {
        gills_set_limit(&machine.gills, vm->cfg.max_bytes);
    }
    for (size_t i = 0; i < vm->gcount; i++) {
        HostGrant *g = &vm->grants[i];
        gills_grant(&machine.gills, g->name, (uint32_t)strlen(g->name),
                    g->base, g->len, g->perms);
    }
    machine.hosts = vm->hosts;
    machine.host_count = (uint32_t)vm->hcount;
    machine.out.fn = embed_sink;
    machine.out.user = vm->cfg.out;
    machine.err.fn = embed_sink;
    machine.err.user = stderr;
    bool ok = vm_run(&machine);
    vm_free(&machine);
    cli_compiled_free(&compiled);

    if (!ok) {
        return set_error(vm, "E9999", "runtime error", file,
                         (BlowfishSpan){0}, BLOW_ERR_RUNTIME);
    }
    clear_error(vm);
    return BLOW_OK;
}

const BlowfishError *blow_last_error(BlowfishVM *vm) {
    if (!vm || !vm->err.code) {
        return NULL;
    }
    return &vm->err;
}
