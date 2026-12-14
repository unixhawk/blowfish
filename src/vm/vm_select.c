#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "vm_internal.h"

typedef struct {
    Channel *ch;
    Value    send;
    bool     is_send;
    bool     is_default;
} SelCase;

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

static bool parse_case(VM *vm, Value item, SelCase *c, const char **err) {
    (void)vm;
    memset(c, 0, sizeof(*c));
    if (item.kind == V_CHANNEL) {
        c->ch = item.as.channel;
        return true;
    }
    if (item.kind != V_MAP) {
        *err = "select cases must be channels or maps";
        return false;
    }
    Value ch, send, def;
    bool has_ch = vm_map_get(item.as.map, value_str("ch", 2), &ch);
    bool has_send = vm_map_get(item.as.map, value_str("send", 4), &send);
    bool has_def = vm_map_get(item.as.map, value_str("default", 7), &def) &&
                   def.kind == V_BOOL && def.as.b;
    if (has_def) {
        if (has_ch || has_send) {
            *err = "a default select case cannot name a channel";
            return false;
        }
        c->is_default = true;
        return true;
    }
    if (!has_ch || ch.kind != V_CHANNEL) {
        *err = "select case needs a channel in `ch`";
        return false;
    }
    c->ch = ch.as.channel;
    if (has_send) {
        c->is_send = true;
        c->send = send;
    }
    return true;
}

static Value pair(VM *vm, uint32_t idx, Value v) {
    List *l = (List *)vm_alloc(vm, sizeof(List));
    l->items = (Value *)vm_alloc(vm, 2 * sizeof(Value));
    l->items[0] = value_int((int64_t)idx);
    l->items[1] = v;
    l->count = 2;
    l->cap = 2;
    return value_list(l);
}

static uint64_t now_ms(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) return 0;
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

void vm_select_pause(VM *vm) {
    if (!vm->current_task && vm->qcount == 0) {
        struct timespec ts = {0, 1000000};
        nanosleep(&ts, NULL);
    }
}

bool vm_op_select(VM *vm, uint32_t argc, uint32_t *ip) {
    if (argc < 1 || argc > 2 || vm->sp < argc) {
        return vm_runtime_error(vm, "select expects cases and a timeout");
    }
    uint32_t base = vm->sp - argc;
    Value list = vm->stack[base];
    if (list.kind != V_LIST) {
        return vm_runtime_error(vm, "select expects a list of cases");
    }
    int64_t timeout = -1;
    if (argc == 2) {
        Value tv = vm->stack[base + 1];
        if (tv.kind != V_INT || tv.as.i < 0) {
            return vm_runtime_error(vm, "select timeout must be a non-negative int");
        }
        timeout = tv.as.i;
    }
    uint64_t *deadline = vm->current_task
                             ? &vm->current_task->select_deadline
                             : &vm->select_deadline;
    if (timeout < 0) *deadline = 0;
    if (timeout > 0 && *deadline == 0) *deadline = now_ms() + (uint64_t)timeout;

    uint32_t n = list.as.list->count;
    uint32_t start = n ? (uint32_t)(vm->steps % n) : 0;
    uint32_t default_idx = UINT32_MAX;
    bool all_closed = true;
    for (uint32_t k = 0; k < n; k++) {
        uint32_t i = (start + k) % n;
        SelCase c;
        const char *err = NULL;
        if (!parse_case(vm, list.as.list->items[i], &c, &err)) {
            return vm_runtime_error(vm, err);
        }
        if (c.is_default) {
            if (default_idx == UINT32_MAX) default_idx = i;
            continue;
        }
        bool ready = false;
        Value v = value_nil();
        if (c.is_send) {
            if (!vm_channel_try_send(c.ch, c.send, &ready, &err)) {
                return vm_runtime_error(vm, err);
            }
            if (ready) {
                *deadline = 0;
                vm->sp = base;
                vm_push(vm, pair(vm, i, value_nil()));
                return true;
            }
            all_closed = false;
        } else {
            bool closed = false;
            if (!vm_channel_try_recv(vm, c.ch, &v, &ready, &closed, &err)) {
                return vm_runtime_error(vm, err);
            }
            if (ready) {
                *deadline = 0;
                vm->sp = base;
                vm_push(vm, pair(vm, i, v));
                return true;
            }
            if (!closed) all_closed = false;
        }
    }
    if (default_idx != UINT32_MAX) {
        *deadline = 0;
        vm->sp = base;
        vm_push(vm, pair(vm, default_idx, value_nil()));
        return true;
    }
    bool timeout_now = timeout == 0 ||
                       (timeout > 0 && now_ms() >= *deadline);
    if (all_closed || timeout_now) {
        if (timeout > 0) *deadline = 0;
        vm->sp = base;
        vm_push(vm, value_nil());
        return true;
    }
    *ip -= 5; /* retry opcode + argc */
    if (vm->current_task) {
        vm->yielded = true;
        return true;
    }
    vm_select_pause(vm);
    return vm_sched_yield_main(vm);
}
