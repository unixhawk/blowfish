#include "vm_internal.h"

/* The MCU profile excludes tasks, threads, channels, Shared and atomics.
 * These stubs keep the core VM linkable and reject the missing opcodes. */

bool vm_task_tick(VM *vm) {
    (void)vm;
    return false;
}

bool vm_task_yield(VM *vm) {
    return vm_runtime_error(vm, "yield is not available in the MCU profile");
}

bool vm_op_dynamic(VM *vm, OpCode op, Chunk *c, uint32_t *ip, Frame *f) {
    if (op == OP_GET_CAPTURE || op == OP_CLOSURE || op == OP_CALL_VALUE) {
        const char *err = NULL;
        bool ok = vm_closure_op(vm, op, c, ip, f, &err);
        return ok ? true : vm_runtime_error(vm, err);
    }
    return vm_runtime_error(vm,
                            "opcode is not available in the MCU profile");
}

void vm_locks_release_above(VM *vm, uint32_t frame) {
    (void)vm;
    (void)frame;
}

void vm_locks_unlock_all(VM *vm) { (void)vm; }
void vm_locks_free(VM *vm) { (void)vm; }
void vm_threads_join_all(VM *vm) { (void)vm; }
void vm_channels_free_all(VM *vm) { (void)vm; }
void vm_shared_free_all(VM *vm) { (void)vm; }
void vm_sharedbuf_free_all(VM *vm) { (void)vm; }
void vm_atom_free_all(VM *vm) { (void)vm; }
