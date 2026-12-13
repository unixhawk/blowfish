#include <pthread.h>
#include <stdlib.h>

#include "vm_internal.h"

static bool primitive(Value v) {
    return v.kind == V_NIL || v.kind == V_BOOL || v.kind == V_INT ||
           v.kind == V_FLOAT;
}

bool vm_op_shared(VM *vm, const char **err) {
    Value v = vm_pop(vm);
    if (!primitive(v)) {
        *err = "Shared holds primitives only";
        return false;
    }
    Shared *s = (Shared *)malloc(sizeof(Shared));
    if (!s) {
        *err = "out of memory";
        return false;
    }
    pthread_mutex_init(&s->lock, NULL);
    s->val = v;

    if (vm->shcount == vm->shcap) {
        uint32_t cap = vm->shcap ? vm->shcap * 2 : 4;
        Shared **p = (Shared **)realloc(vm->shares, cap * sizeof(Shared *));
        if (!p) {
            pthread_mutex_destroy(&s->lock);
            free(s);
            *err = "out of memory";
            return false;
        }
        vm->shares = p;
        vm->shcap = cap;
    }
    vm->shares[vm->shcount++] = s;
    vm_push(vm, value_shared(s));
    return true;
}

bool vm_shared_method(VM *vm, MethodId m, Value obj, uint32_t argc,
                      Value arg, Value *result, bool *handled,
                      const char **err) {
    (void)vm;
    Shared *s = obj.as.shared;
    if (m == M_GET && argc == 0) {
        *handled = true;
        pthread_mutex_lock(&s->lock);
        *result = s->val;
        pthread_mutex_unlock(&s->lock);
        return true;
    }
    if (m == M_SET && argc == 1) {
        *handled = true;
        if (!primitive(arg)) {
            *err = "Shared.set expects a primitive";
            return false;
        }
        pthread_mutex_lock(&s->lock);
        if (arg.kind != s->val.kind) {
            pthread_mutex_unlock(&s->lock);
            *err = "Shared.set type mismatch";
            return false;
        }
        s->val = arg;
        pthread_mutex_unlock(&s->lock);
        *result = value_nil();
        return true;
    }
    if (m == M_ADD && argc == 1) {
        *handled = true;
        if (arg.kind != V_INT && arg.kind != V_FLOAT) {
            *err = "Shared.add expects an int or float";
            return false;
        }
        pthread_mutex_lock(&s->lock);
        if (arg.kind != s->val.kind) {
            pthread_mutex_unlock(&s->lock);
            *err = "Shared.add type mismatch";
            return false;
        }
        if (s->val.kind == V_INT) {
            s->val = value_int(s->val.as.i + arg.as.i);
        } else {
            s->val = value_float(s->val.as.f + arg.as.f);
        }
        *result = s->val;
        pthread_mutex_unlock(&s->lock);
        return true;
    }
    *handled = false;
    return true;
}

void vm_shared_free_all(VM *vm) {
    for (uint32_t i = 0; i < vm->shcount; i++) {
        Shared *s = vm->shares[i];
        pthread_mutex_destroy(&s->lock);
        free(s);
    }
    free(vm->shares);
    vm->shares = NULL;
    vm->shcount = 0;
    vm->shcap = 0;
}
