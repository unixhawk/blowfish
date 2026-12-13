#include "vm_internal.h"

bool vm_throw(VM *vm, Value ex, const char **err) {
    while (vm->hcount > 0) {
        Handler h = vm->handlers[--vm->hcount];
        if (h.frame >= vm->fp || vm->frames[h.frame].chunk != h.chunk) {
            continue;
        }
        vm_locks_release_above(vm, h.frame);
        vm->fp = h.frame + 1;
        vm->sp = h.sp;
        Frame *f = &vm->frames[vm->fp - 1];
        f->ip = h.catch_ip;
        vm_push(vm, ex);
        return true;
    }
    vm_locks_unlock_all(vm);
    vm_err_cstr(vm, "uncaught exception: ");
    Value s = vm_value_str(vm, ex);
    vm_err_write(vm, s.as.str.s, s.as.str.len);
    vm_err_cstr(vm, "\n");
    vm->reported = true;
    *err = "uncaught exception";
    return false;
}
