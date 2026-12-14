#include "vm_internal.h"

bool vm_object_op(VM *vm, OpCode op, Chunk *c, uint32_t *ip,
                  const char **err) {
    switch (op) {
    case OP_INVOKE: {
        uint32_t name = vm_read_u32(c, ip);
        uint32_t argc = vm_read_u32(c, ip);
        return vm_invoke(vm, name, argc, err);
    }
    case OP_INVOKE_STATIC: {
        uint32_t cls = vm_read_u32(c, ip);
        uint32_t name = vm_read_u32(c, ip);
        uint32_t argc = vm_read_u32(c, ip);
        return vm_invoke_static(vm, cls, name, argc, err);
    }
    case OP_NEW: {
        uint32_t cls = vm_read_u32(c, ip);
        uint32_t argc = vm_read_u32(c, ip);
        return vm_op_new(vm, cls, argc, err);
    }
    case OP_FIELD_GET: {
        uint32_t name = vm_read_u32(c, ip);
        return vm_field_get(vm, name, err);
    }
    case OP_FIELD_SET: {
        uint32_t name = vm_read_u32(c, ip);
        return vm_field_set(vm, name, err);
    }
    case OP_NEW_ENUM: {
        uint32_t eid = vm_read_u32(c, ip);
        uint32_t vid = vm_read_u32(c, ip);
        uint32_t argc = vm_read_u32(c, ip);
        return vm_op_new_enum(vm, eid, vid, argc, err);
    }
    case OP_DEVICE: {
        uint32_t cls = vm_read_u32(c, ip);
        return vm_op_device(vm, cls, err);
    }
    case OP_ENUM_IS: {
        uint32_t eid = vm_read_u32(c, ip);
        uint32_t vid = vm_read_u32(c, ip);
        return vm_op_enum_is(vm, eid, vid, err);
    }
    case OP_ENUM_ARG: {
        uint32_t idx = vm_read_u32(c, ip);
        return vm_op_enum_arg(vm, idx, err);
    }
    default:
        *err = "bad object opcode";
        return false;
    }
}
