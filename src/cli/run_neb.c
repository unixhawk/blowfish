#include <stdio.h>

#include "cli.h"
#include "native_load.h"
#include "neb.h"
#include "vm.h"

static void out_sink(void *user, const char *data, size_t len) {
    fwrite(data, 1, len, (FILE *)user);
}

int cli_run_neb(const char *path) {
    Program prog;
    program_init(&prog);

    char err[256];
    if (!neb_read(&prog, path, err, sizeof(err))) {
        fprintf(stderr, "blow: %s: %s\n", path, err);
        program_free(&prog);
        return 1;
    }

    NativeLib lib;
    if (!native_lib_open(&lib, path)) {
        program_free(&prog);
        return 1;
    }

    VM vm;
    vm_init(&vm, &prog);
    vm.out.fn = out_sink;
    vm.out.user = stdout;
    vm.err.fn = out_sink;
    vm.err.user = stderr;
    native_lib_apply(&lib, &vm);
    bool ok = vm_run(&vm);
    vm_free(&vm);
    native_lib_close(&lib);
    program_free(&prog);
    return ok ? 0 : 1;
}
