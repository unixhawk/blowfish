#include "vm_internal.h"

bool vm_collection_op(VM *vm, OpCode op, Chunk *c, uint32_t *ip,
                      const char **err) {
    switch (op) {
    case OP_LIST:
        vm_op_list(vm, vm_read_u32(c, ip));
        return true;
    case OP_INDEX:
        return vm_index_stack(vm, err);
    case OP_LEN:
        return vm_len_stack(vm, err);
    case OP_MAP:
        vm_op_map(vm, vm_read_u32(c, ip));
        return true;
    case OP_INDEX_SET:
        return vm_op_index_set_stack(vm, err);
    case OP_MAP_KEY:
    case OP_MAP_VAL:
        return vm_op_map_at_stack(vm, op == OP_MAP_KEY, err);
    default:
        *err = "bad collection opcode";
        return false;
    }
}
