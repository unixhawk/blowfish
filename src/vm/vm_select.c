#include <pthread.h>
#include <time.h>

#include "vm_internal.h"

bool vm_channel_try_recv(VM *vm, Channel *ch, Value *out, bool *ready,
                         bool *closed, const char **err) {
    (void)err;
    pthread_mutex_lock(&ch->lock);
    *ready = ch->count > 0;
    *closed = ch->closed && ch->count == 0;
    Value v = value_nil();
    if (*ready) v = vm_channel_dequeue(ch);
    pthread_mutex_unlock(&ch->lock);
    if (*ready) *out = vm_channel_adopt(vm, v);
    return true;
}

bool vm_select(VM *vm, Value list, Value *out, bool *done, const char **err) {
    if (list.kind != V_LIST) {
        *err = "select expects a list of channels";
        return false;
    }
    *done = false;
    uint32_t n = list.as.list->count;
    if (n == 0) {
        *out = value_nil();
        *done = true;
        return true;
    }
    uint32_t start = vm->steps % n;
    bool all_closed = true;
    for (uint32_t k = 0; k < n; k++) {
        uint32_t i = (start + k) % n;
        Value obj = list.as.list->items[i];
        if (obj.kind != V_CHANNEL) {
            *err = "select expects channels";
            return false;
        }
        bool ready = false, closed = false;
        Value v = value_nil();
        if (!vm_channel_try_recv(vm, obj.as.channel, &v, &ready, &closed,
                                 err)) {
            return false;
        }
        if (ready) {
            List *r = (List *)vm_alloc(vm, sizeof(List));
            r->items = (Value *)vm_alloc(vm, 2 * sizeof(Value));
            r->items[0] = value_int((int64_t)i);
            r->items[1] = v;
            r->count = 2;
            r->cap = 2;
            *out = value_list(r);
            *done = true;
            return true;
        }
        if (!closed) all_closed = false;
    }
    if (all_closed) {
        *out = value_nil();
        *done = true;
    }
    return true;
}

bool vm_op_select(VM *vm, uint32_t *ip) {
    Value out;
    bool done = false;
    const char *err = NULL;
    if (vm->sp == 0) {
        return vm_runtime_error(vm, "select: missing channel list");
    }
    if (!vm_select(vm, vm->stack[vm->sp - 1], &out, &done, &err)) {
        return vm_runtime_error(vm, err);
    }
    if (done) {
        (void)vm_pop(vm);
        vm_push(vm, out);
        return true;
    }
    *ip -= 1; /* retry the opcode after the yield */
    if (vm->current_task) {
        vm->yielded = true;
        return true;
    }
    vm_select_pause(vm);
    return vm_sched_yield_main(vm);
}

void vm_select_pause(VM *vm) {
    if (!vm->current_task && vm->qcount == 0) {
        struct timespec ts = {0, 1000000};
        nanosleep(&ts, NULL);
    }
}
