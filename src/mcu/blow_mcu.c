#include <stdio.h>
#include <string.h>

#include "blow_mcu.h"
#include "bytecode.h"
#include "neb.h"
#include "vm.h"

BlowMcuStatus blow_mcu_run(const uint8_t *neb, size_t len,
                           const BlowMcuConfig *cfg, char *err,
                           size_t errcap) {
    if (!neb || len == 0) {
        if (err && errcap) {
            snprintf(err, errcap, "empty bytecode");
        }
        return BLOW_MCU_LOAD;
    }

    Program prog;
    program_init(&prog);
    if (!neb_read_mem(&prog, neb, len, err, errcap)) {
        program_free(&prog);
        return BLOW_MCU_LOAD;
    }

    VM vm;
    vm_init(&vm, &prog);
    if (cfg) {
        vm.out.fn = cfg->write;
        vm.out.user = cfg->user;
        vm.err = vm.out;
        if (cfg->max_bytes) {
            gills_set_limit(&vm.gills, cfg->max_bytes);
        }
    }
    bool ok = vm_run(&vm);
    vm_free(&vm);
    program_free(&prog);
    return ok ? BLOW_MCU_OK : BLOW_MCU_RUNTIME;
}
