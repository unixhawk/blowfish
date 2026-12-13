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
#ifndef BLOW_PROFILE_MCU
    case V_TASK:
        if (m == M_AWAIT && argc == 0) {
            *handled = true;
            return vm_task_await(vm, obj.as.task, result, err);
        }
        *handled = false;
        return true;
    case V_THREAD:
        if (m == M_JOIN && argc == 0) {
            *handled = true;
            return vm_thread_join(vm, obj.as.thread, result, err);
        }
        *handled = false;
        return true;
    case V_SHARED:
        return vm_shared_method(vm, m, obj, argc, arg, result, handled,
                                err);
    case V_ATOM:
        return vm_atom_method(vm, m, obj, argc, arg, arg2, result, handled,
                              err);
    case V_CHANNEL:
        if (m == M_SEND && argc == 1) {
            *handled = true;
            if (!vm_channel_send(obj.as.channel, arg, err)) {
                return false;
            }
            *result = value_nil();
            return true;
        }
        if (m == M_RECV && argc == 0) {
            *handled = true;
            return vm_channel_recv(vm, obj.as.channel, result, err);
        }
        if (m == M_CLOSE && argc == 0) {
            *handled = true;
            if (!vm_channel_close(obj.as.channel, err)) {
                return false;
            }
            *result = value_nil();
            return true;
        }
        *handled = false;
        return true;
#endif
    default:
        *handled = false;
        return true;
    }
}
