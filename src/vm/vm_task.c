#include <stdlib.h>
#include <string.h>

#include "vm_internal.h"

void vm_task_save(VM *vm, Task *t) {
    t->stack = vm->stack;
    t->sp = vm->sp;
    t->scap = vm->scap;
    t->frames = vm->frames;
    t->fp = vm->fp;
    t->fcap = vm->fcap;
    t->handlers = vm->handlers;
    t->hcount = vm->hcount;
    t->hcap = vm->hcap;
    t->steps = vm->steps;
    t->select_deadline = vm->select_deadline;
}

void vm_task_release(VM *vm, Task *t) {
    free(vm->stack);
    free(vm->frames);
    free(vm->handlers);
    vm->stack = NULL;
    vm->sp = 0;
    vm->scap = 0;
    vm->frames = NULL;
    vm->fp = 0;
    vm->fcap = 0;
    vm->handlers = NULL;
    vm->hcount = 0;
    vm->hcap = 0;
    t->stack = NULL;
    t->frames = NULL;
    t->handlers = NULL;
    t->sp = t->fp = 0;
}

void vm_task_start(VM *vm, Task *t) {
    vm->stack = NULL;
    vm->sp = 0;
    vm->scap = 0;
    vm->frames = NULL;
    vm->fp = 0;
    vm->fcap = 0;
    vm->handlers = NULL;
    vm->hcount = 0;
    vm->hcap = 0;
    vm->steps = vm->quantum;
    vm->select_deadline = 0;
    t->select_deadline = 0;
    t->handlers = NULL;
    t->hcount = 0;
    t->hcap = 0;
    for (uint32_t i = 0; i < t->argc; i++) {
        vm_push(vm, t->args[i]);
    }
    vm_call_stack(vm, t->chunk, t->argc);
    t->started = true;
}

bool vm_op_spawn(VM *vm, uint32_t chunk, uint32_t argc, const char **err) {
    if (argc > vm->sp) {
        *err = "spawn: missing arguments";
        return false;
    }
    Task *t = (Task *)vm_alloc(vm, sizeof(Task));
    t->chunk = chunk;
    t->argc = argc;
    t->done = false;
    t->result = value_nil();

    uint32_t start = vm->sp - argc;
    if (argc) {
        t->args = (Value *)vm_alloc(vm, argc * sizeof(Value));
        for (uint32_t i = 0; i < argc; i++) {
            t->args[i] = vm->stack[start + i];
        }
    }
    if (!vm_task_enqueue(vm, t)) {
        *err = "out of memory";
        return false;
    }
    vm->sp = start;
    vm_push(vm, value_task(t));
    return true;
}

bool vm_task_enqueue(VM *vm, Task *t) {
    if (vm->qhead > 0 && vm->qhead + vm->qcount == vm->qcap) {
        memmove(vm->runq, vm->runq + vm->qhead,
                (size_t)vm->qcount * sizeof(Task *));
        vm->qhead = 0;
    }
    if (vm->qcount == vm->qcap) {
        uint32_t cap = vm->qcap ? vm->qcap * 2 : 8;
        Task **p = (Task **)realloc(vm->runq, cap * sizeof(Task *));
        if (!p) {
            return false;
        }
        vm->runq = p;
        vm->qcap = cap;
    }
    vm->runq[vm->qhead + vm->qcount] = t;
    vm->qcount++;
    return true;
}

bool vm_task_yield(VM *vm) {
    if (vm->lcount > 0) {
        return vm_runtime_error(vm, "cannot yield while holding a lock");
    }
    if (vm->current_task) {
        vm_push(vm, value_nil());
        vm->yielded = true;
        return true;
    }
    if (!vm_sched_yield_main(vm)) {
        return false;
    }
    vm_push(vm, value_nil());
    return true;
}

bool vm_op_dynamic(VM *vm, OpCode op, Chunk *c, uint32_t *ip, Frame *f) {
    const char *err = NULL;
    bool ok;
    if (op == OP_SELECT) return vm_op_select(vm, vm_read_u32(c, ip), ip);
    if (op == OP_CHANNEL) {
        ok = vm_op_channel(vm, &err);
    } else if (op == OP_SHARED) {
        ok = vm_op_shared(vm, &err);
    } else if (op == OP_ATOM) {
        ok = vm_op_atom(vm, &err);
    } else if (op == OP_GET_CAPTURE || op == OP_CLOSURE ||
               op == OP_CALL_VALUE) {
        ok = vm_closure_op(vm, op, c, ip, f, &err);
    } else if (op == OP_LOCK_BEGIN) {
        ok = vm_op_lock_begin(vm, &err);
    } else if (op == OP_LOCK_END) {
        ok = vm_op_lock_end(vm, &err);
    } else {
        uint32_t chunk = vm_read_u32(c, ip);
        uint32_t argc = vm_read_u32(c, ip);
        ok = op == OP_SPAWN ? vm_op_spawn(vm, chunk, argc, &err)
                            : vm_op_thread(vm, chunk, argc, &err);
    }
    return ok ? true : vm_runtime_error(vm, err);
}

bool vm_task_tick(VM *vm) {
    if (!vm->current_task) {
        return false;
    }
    if (vm->lcount > 0) {
        /* A lock callback is a critical section: preempting it could let
         * another task block on the same mutex on this single thread. */
        return false;
    }
    if (vm->steps == 0) {
        vm->steps = vm->quantum;
        vm->yielded = true;
        return true;
    }
    vm->steps--;
    return false;
}

Task *vm_task_next(VM *vm) {
    while (vm->qcount > 0) {
        Task *t = vm->runq[vm->qhead++];
        vm->qcount--;
        if (!t->done) {
            return t;
        }
    }
    vm->qhead = 0;
    return NULL;
}
