#include "vm_internal.h"

void vm_out_write(VM *vm, const char *data, size_t len) {
    if (vm->out.fn && len) {
        vm->out.fn(vm->out.user, data, len);
    }
}

void vm_out_cstr(VM *vm, const char *s) {
    size_t n = 0;
    while (s[n]) {
        n++;
    }
    vm_out_write(vm, s, n);
}

static BlowSink *err_sink(VM *vm) {
    return vm->err.fn ? &vm->err : &vm->out;
}

void vm_err_write(VM *vm, const char *data, size_t len) {
    BlowSink *s = err_sink(vm);
    if (s->fn && len) {
        s->fn(s->user, data, len);
    }
}

void vm_err_cstr(VM *vm, const char *s) {
    size_t n = 0;
    while (s[n]) {
        n++;
    }
    vm_err_write(vm, s, n);
}
