#include "vm_internal.h"

bool vm_special_method(VM *vm, MethodId m, Value obj, uint32_t argc,
                       Value arg, Value arg2, Value *result, bool *handled,
                       const char **err) {
    switch (obj.kind) {
    case V_STR:
        return vm_string_method(vm, m, obj, argc, arg, result, handled,
                                err);
    case V_LIST:
        return vm_list_method(vm, m, obj, argc, arg, result, handled, err);
    case V_PTR:
        return vm_ptr_method(vm, m, obj, argc, arg, result, handled, err);
    case V_SLICE:
        return vm_slice_method(vm, m, obj, argc, arg, arg2, result, handled,
                               err);
    default:
        *handled = false;
        return true;
    }
}
