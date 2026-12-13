#include <stdio.h>

#include "vm_internal.h"

void vm_print_stack(VM *vm, uint32_t argc, FILE *out) {
    uint32_t start = vm->sp - argc;
    for (uint32_t i = 0; i < argc; i++) {
        if (i) {
            fputc(' ', out);
        }
        value_print(out, vm->stack[start + i]);
    }
    fputc('\n', out);
    vm->sp = start;
    vm_push(vm, value_nil());
}
