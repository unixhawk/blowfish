#include <stdio.h>

#include "cli.h"
#include "cli_common.h"
#include "cli_compile.h"
#include "neb.h"
#include "vm.h"

int cli_run(const char *path) {
    if (neb_is_file(path)) {
        return cli_run_neb(path);
    }

    CliCompiled c;
    int st = cli_compile(path, &c);
    if (st) {
        return st;
    }

    VM vm;
    vm_init(&vm, &c.prog);
    cli_vm_sink(&vm, stdout);
    bool ok = vm_run(&vm);
    vm_free(&vm);
    cli_compiled_free(&c);
    return ok ? 0 : 1;
}
