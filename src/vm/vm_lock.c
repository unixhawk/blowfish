#include <pthread.h>
#include <stdlib.h>

#include "vm_internal.h"
#include "vm_sharedval.h"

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
    Value cur;
    if (!sv_to_value(vm, s->val, &cur, err)) {
        pthread_mutex_unlock(&s->lock);
        return false;
    }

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
    e->arg = cur;
    e->frame = vm->fp - 1;
    e->kind = s->val->kind;

    vm->stack[vm->sp - 2] = clv;
    vm->stack[vm->sp - 1] = cur;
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
    Value next = r.kind == V_NIL ? e->arg : r;
    SV *nv = sv_from_value(vm, next, err);
    if (!nv) {
        pthread_mutex_unlock(&e->shared->lock);
        vm->lcount--;
        return false;
    }
    if (nv->kind != e->kind) {
        sv_free(nv);
        pthread_mutex_unlock(&e->shared->lock);
        vm->lcount--;
        *err = "Shared.lock type mismatch";
        return false;
    }
    sv_free(e->shared->val);
    e->shared->val = nv;
    pthread_mutex_unlock(&e->shared->lock);
    vm->lcount--;
    vm_push(vm, next);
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
