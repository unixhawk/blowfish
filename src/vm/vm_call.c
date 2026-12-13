#include "vm_internal.h"

void vm_call_stack(VM *vm, uint32_t chunk, uint32_t argc) {
    Chunk *callee = &vm->prog->chunks[chunk];
    uint32_t base = vm->sp - argc;
    while (vm->sp < base + (uint32_t)callee->local_count) {
        vm_push(vm, value_nil());
    }
    vm_push_frame(vm, chunk, base);
}
