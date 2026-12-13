#include "vm_internal.h"

void vm_print_stack(VM *vm, uint32_t argc) {
    uint32_t start = vm->sp - argc;
    for (uint32_t i = 0; i < argc; i++) {
        if (i) {
            vm_out_write(vm, " ", 1);
        }
        Value s = vm_value_str(vm, vm->stack[start + i]);
        vm_out_write(vm, s.as.str.s, s.as.str.len);
    }
    vm_out_write(vm, "\n", 1);
    vm->sp = start;
    vm_push(vm, value_nil());
}
