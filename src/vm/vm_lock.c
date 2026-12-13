#include <pthread.h>
#include <stdlib.h>

#include "vm_internal.h"

static bool storable(Value v) {
    return v.kind == V_BOOL || v.kind == V_INT || v.kind == V_FLOAT;
}

bool vm_op_lock_begin(VM *vm, const char **err) {
    if (vm->sp < 2) {
        *err = "lock: missing arguments";
        return false;
    }
    Value clv = vm->stack[vm->sp - 1];
    Value shv = vm->stack[vm->sp - 2];
    if (shv.kind != V_SHARED) {
        *err = "lock requires a Shared value";
        return false;
    }
    if (clv.kind != V_FUNC) {
        *err = "lock requires a function";
        return false;
    }
    Closure *cl = clv.as.closure;
    Chunk *callee = &vm->prog->chunks[cl->chunk];
    if (callee->arity != 1) {
        *err = "lock callback must take one argument";
        return false;
    }

    Shared *s = shv.as.shared;
    pthread_mutex_lock(&s->lock);

    if (vm->lcount == vm->lcap) {
        uint32_t cap = vm->lcap ? vm->lcap * 2 : 4;
        LockEntry *p =
            (LockEntry *)realloc(vm->locks, cap * sizeof(LockEntry));
        if (!p) {
            pthread_mutex_unlock(&s->lock);
            *err = "out of memory";
            return false;
        }
        vm->locks = p;
        vm->lcap = cap;
    }
    LockEntry *e = &vm->locks[vm->lcount++];
    e->shared = s;
    e->old = s->val;
    e->frame = vm->fp - 1;

    vm->stack[vm->sp - 2] = clv;
    vm->stack[vm->sp - 1] = s->val;
    if (!vm_op_call_value(vm, 1, err)) {
        vm->lcount--;
        pthread_mutex_unlock(&s->lock);
        return false;
    }
    return true;
}

bool vm_op_lock_end(VM *vm, const char **err) {
    if (vm->lcount == 0) {
        *err = "lock end without a lock";
        return false;
    }
    LockEntry *e = &vm->locks[vm->lcount - 1];
    Value r = vm_pop(vm);
    Value out = e->old;
    if (r.kind == V_NIL) {
        out = e->old;
    } else if (storable(r) && r.kind == e->old.kind) {
        e->shared->val = r;
        out = r;
    } else {
        pthread_mutex_unlock(&e->shared->lock);
        vm->lcount--;
        *err = "lock callback must return nil or match the Shared type";
        return false;
    }
    pthread_mutex_unlock(&e->shared->lock);
    vm->lcount--;
    vm_push(vm, out);
    return true;
}

void vm_locks_release_above(VM *vm, uint32_t frame) {
    while (vm->lcount > 0 && vm->locks[vm->lcount - 1].frame >= frame) {
        LockEntry *e = &vm->locks[--vm->lcount];
        pthread_mutex_unlock(&e->shared->lock);
    }
}

void vm_locks_unlock_all(VM *vm) {
    while (vm->lcount > 0) {
        LockEntry *e = &vm->locks[--vm->lcount];
        pthread_mutex_unlock(&e->shared->lock);
    }
}

void vm_locks_free(VM *vm) {
    free(vm->locks);
    vm->locks = NULL;
    vm->lcap = 0;
}
