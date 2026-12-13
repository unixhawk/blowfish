#include <pthread.h>
#include <stdlib.h>

#include "vm_internal.h"
#include "vm_sharedval.h"

bool vm_op_shared(VM *vm, const char **err) {
    Value v = vm_pop(vm);
    SV *sv = sv_from_value(vm, v, err);
    if (!sv) {
        return false;
    }
    Shared *s = (Shared *)malloc(sizeof(Shared));
    if (!s) {
        sv_free(sv);
        *err = "out of memory";
        return false;
    }
    pthread_mutex_init(&s->lock, NULL);
    s->val = sv;

    if (vm->shcount == vm->shcap) {
        uint32_t cap = vm->shcap ? vm->shcap * 2 : 4;
        Shared **p = (Shared **)realloc(vm->shares, cap * sizeof(Shared *));
        if (!p) {
            pthread_mutex_destroy(&s->lock);
            sv_free(sv);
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
    Shared *s = obj.as.shared;
    if (m == M_GET && argc == 0) {
        *handled = true;
        pthread_mutex_lock(&s->lock);
        bool ok = sv_to_value(vm, s->val, result, err);
        pthread_mutex_unlock(&s->lock);
        return ok;
    }
    if (m == M_SET && argc == 1) {
        *handled = true;
        SV *nv = sv_from_value(vm, arg, err);
        if (!nv) {
            return false;
        }
        pthread_mutex_lock(&s->lock);
        if (nv->kind != s->val->kind) {
            pthread_mutex_unlock(&s->lock);
            sv_free(nv);
            *err = "Shared.set type mismatch";
            return false;
        }
        sv_free(s->val);
        s->val = nv;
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
        if (s->val->kind == SV_INT && arg.kind == V_INT) {
            s->val->as.i += arg.as.i;
            *result = value_int(s->val->as.i);
        } else if (s->val->kind == SV_FLOAT && arg.kind == V_FLOAT) {
            s->val->as.f += arg.as.f;
            *result = value_float(s->val->as.f);
        } else {
            pthread_mutex_unlock(&s->lock);
            *err = "Shared.add type mismatch";
            return false;
        }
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
        sv_free(s->val);
        free(s);
    }
    free(vm->shares);
    vm->shares = NULL;
    vm->shcount = 0;
    vm->shcap = 0;
}
