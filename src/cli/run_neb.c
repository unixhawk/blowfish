#include <stdio.h>

#include "cli.h"
#include "native_load.h"
#include "neb.h"
#include "vm.h"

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
    native_lib_apply(&lib, &vm);
    bool ok = vm_run(&vm, stdout);
    vm_free(&vm);
    native_lib_close(&lib);
    program_free(&prog);
    return ok ? 0 : 1;
}
