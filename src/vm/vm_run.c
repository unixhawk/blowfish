#include "vm_internal.h"

bool vm_run(VM *vm, FILE *out) {
    vm->out = out;

    uint32_t main_chunk = vm->prog->main_chunk;
    if (main_chunk == BLOW_NO_CHUNK) {
        return vm_runtime_error("no main chunk");
    }

    Chunk *main = &vm->prog->chunks[main_chunk];
    vm_push_frame(vm, main_chunk, 0);
    for (int i = 0; i < main->local_count; i++) {
        vm_push(vm, value_nil());
    }

    Value result;
    return vm_exec(vm, 0, &result);
}
