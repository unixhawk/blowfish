#include <stdio.h>

#include "vm_internal.h"

bool vm_throw(VM *vm, Value ex, const char **err) {
    if (vm->hcount == 0) {
        vm_locks_unlock_all(vm);
        fputs("uncaught exception: ", stderr);
        value_print(stderr, ex);
        fputc('\n', stderr);
        *err = "uncaught exception";
        return false;
    }
    Handler h = vm->handlers[--vm->hcount];
    vm_locks_release_above(vm, h.frame);
    vm->fp = h.frame + 1;
    vm->sp = h.sp;
    Frame *f = &vm->frames[vm->fp - 1];
    f->ip = h.catch_ip;
    vm_push(vm, ex);
    return true;
}
