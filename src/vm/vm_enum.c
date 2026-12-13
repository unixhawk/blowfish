#include "vm_internal.h"

bool vm_op_new_enum(VM *vm, uint32_t enum_id, uint32_t variant_id,
                    uint32_t argc, const char **err) {
    if (vm->sp < argc + 1 || vm->sp == 0) {
        *err = "enum: missing discriminant";
        return false;
    }
    uint32_t start = vm->sp - argc;
    Value num = vm->stack[start - 1];
    if (num.kind != V_INT) {
        *err = "enum: bad discriminant";
        return false;
    }

    EnumVal *e = (EnumVal *)vm_alloc(vm, sizeof(EnumVal));
    uint32_t len = 0;
    e->enum_text = program_name(vm->prog, enum_id, &len);
    e->enum_len = len;
    e->variant_text = program_name(vm->prog, variant_id, &len);
    e->variant_len = len;
    e->enum_name = enum_id;
    e->variant_name = variant_id;
    e->number = num.as.i;
    e->count = argc;
    if (argc) {
        e->items = (Value *)vm_alloc(vm, argc * sizeof(Value));
        for (uint32_t i = 0; i < argc; i++) {
            e->items[i] = vm->stack[start + i];
        }
    }

    vm->sp = start - 1;
    vm_push(vm, value_enum(e));
    return true;
}

bool vm_op_enum_is(VM *vm, uint32_t variant_id, const char **err) {
    Value v = vm_pop(vm);
    if (v.kind != V_ENUM) {
        *err = "match pattern requires an enum value";
        return false;
    }
    bool hit = v.as.enumv->variant_name == variant_id;
    vm_push(vm, value_bool(hit));
    return true;
}

bool vm_op_enum_arg(VM *vm, uint32_t index, const char **err) {
    Value v = vm_pop(vm);
    if (v.kind != V_ENUM || index >= v.as.enumv->count) {
        *err = "enum pattern: bad payload";
        return false;
    }
    vm_push(vm, v.as.enumv->items[index]);
    return true;
}
