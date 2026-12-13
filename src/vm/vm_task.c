#include <stdlib.h>
#include <string.h>

#include "vm_internal.h"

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
    vm->sp = start;
    vm_push(vm, value_task(t));
    vm_task_enqueue(vm, t);
    return true;
}

void vm_task_enqueue(VM *vm, Task *t) {
    if (vm->qhead > 0 && vm->qhead + vm->qcount == vm->qcap) {
        memmove(vm->runq, vm->runq + vm->qhead,
                (size_t)vm->qcount * sizeof(Task *));
        vm->qhead = 0;
    }
    if (vm->qcount == vm->qcap) {
        uint32_t cap = vm->qcap ? vm->qcap * 2 : 8;
        Task **p = (Task **)realloc(vm->runq, cap * sizeof(Task *));
        if (!p) {
            return;
        }
        vm->runq = p;
        vm->qcap = cap;
    }
    vm->runq[vm->qhead + vm->qcount] = t;
    vm->qcount++;
}

bool vm_task_yield(VM *vm) {
    Task *t = vm_task_next(vm);
    if (t) {
        Value r;
        const char *err = NULL;
        if (!vm_task_await(vm, t, &r, &err)) {
            return false;
        }
    }
    vm_push(vm, value_nil());
    return true;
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

bool vm_task_await(VM *vm, Task *t, Value *result, const char **err) {
    if (t->done) {
        *result = t->result;
        return true;
    }
    uint32_t stop_fp = vm->fp;
    for (uint32_t i = 0; i < t->argc; i++) {
        vm_push(vm, t->args[i]);
    }
    vm_call_stack(vm, t->chunk, t->argc);

    Value r;
    if (!vm_exec(vm, stop_fp, &r)) {
        *err = "task failed";
        return false;
    }
    t->done = true;
    t->result = r;
    *result = r;
    return true;
}
