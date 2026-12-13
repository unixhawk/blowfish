#include <stdio.h>

#include "cli.h"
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

    VM vm;
    vm_init(&vm, &prog);
    bool ok = vm_run(&vm, stdout);
    vm_free(&vm);
    program_free(&prog);
    return ok ? 0 : 1;
}
