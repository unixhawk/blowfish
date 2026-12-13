#include <stdlib.h>

#include "vm_internal.h"

typedef struct {
    Value   *stack;
    uint32_t sp;
    uint32_t scap;
    Frame   *frames;
    uint32_t fp;
    uint32_t fcap;
} Ctx;

static void ctx_save(VM *vm, Ctx *c) {
    c->stack = vm->stack;
    c->sp = vm->sp;
    c->scap = vm->scap;
    c->frames = vm->frames;
    c->fp = vm->fp;
    c->fcap = vm->fcap;
}

static void ctx_load(VM *vm, Ctx *c) {
    vm->stack = c->stack;
    vm->sp = c->sp;
    vm->scap = c->scap;
    vm->frames = c->frames;
    vm->fp = c->fp;
    vm->fcap = c->fcap;
}

static void task_save(VM *vm, Task *t) {
    t->stack = vm->stack;
    t->sp = vm->sp;
    t->scap = vm->scap;
    t->frames = vm->frames;
    t->fp = vm->fp;
    t->fcap = vm->fcap;
}

static void task_release(VM *vm, Task *t) {
    free(vm->stack);
    free(vm->frames);
    vm->stack = NULL;
    vm->sp = 0;
    vm->scap = 0;
    vm->frames = NULL;
    vm->fp = 0;
    vm->fcap = 0;
    t->stack = NULL;
    t->frames = NULL;
    t->sp = t->fp = 0;
}

static void task_start(VM *vm, Task *t) {
    vm->stack = NULL;
    vm->sp = 0;
    vm->scap = 0;
    vm->frames = NULL;
    vm->fp = 0;
    vm->fcap = 0;
    for (uint32_t i = 0; i < t->argc; i++) {
        vm_push(vm, t->args[i]);
    }
    vm_call_stack(vm, t->chunk, t->argc);
    t->started = true;
}

static bool task_step(VM *vm, Task *t, const char **err) {
    if (!t->started) {
        task_start(vm, t);
    } else {
        Ctx c = {t->stack, t->sp, t->scap, t->frames, t->fp, t->fcap};
        ctx_load(vm, &c);
        t->stack = NULL;
        t->frames = NULL;
    }
    vm->current_task = t;
    vm->yielded = false;
    vm->steps = vm->quantum;

    Value r;
    if (!vm_exec(vm, 0, &r)) {
        task_release(vm, t);
        vm->current_task = NULL;
        *err = "task failed";
        return false;
    }
    if (vm->yielded) {
        task_save(vm, t);
        vm->current_task = NULL;
        vm_task_enqueue(vm, t);
        return true;
    }
    t->done = true;
    t->result = r;
    task_release(vm, t);
    vm->current_task = NULL;
    return true;
}

bool vm_sched_await(VM *vm, Task *target, bool has_target, Value *out,
                    const char **err) {
    Ctx caller;
    ctx_save(vm, &caller);
    Task *caller_task = vm->current_task;
    Task *goal = has_target ? target : NULL;

    for (;;) {
        if (has_target && target->done) {
            break;
        }
        Task *t = vm_task_next(vm);
        if (!t) {
            ctx_load(vm, &caller);
            vm->current_task = caller_task;
            *err = "deadlock: no runnable task";
            return false;
        }
        if (!has_target && !goal) {
            goal = t;
        }
        if (!task_step(vm, t, err)) {
            ctx_load(vm, &caller);
            vm->current_task = caller_task;
            return false;
        }
        if (!has_target && goal->done) {
            break;
        }
    }

    ctx_load(vm, &caller);
    vm->current_task = caller_task;
    if (out) {
        *out = has_target ? target->result : value_nil();
    }
    return true;
}

bool vm_sched_yield_main(VM *vm) {
    Ctx caller;
    ctx_save(vm, &caller);
    Task *caller_task = vm->current_task;
    Task *t = vm_task_next(vm);
    if (t) {
        const char *err = NULL;
        if (!task_step(vm, t, &err)) {
            ctx_load(vm, &caller);
            vm->current_task = caller_task;
            return vm_runtime_error(vm, err);
        }
    }
    ctx_load(vm, &caller);
    vm->current_task = caller_task;
    vm->yielded = false;
    return true;
}

bool vm_task_await(VM *vm, Task *t, Value *result, const char **err) {
    if (vm->lcount > 0) {
        *err = "cannot await while holding a lock";
        return false;
    }
    if (t->done) {
        *result = t->result;
        return true;
    }
    if (vm->current_task == t) {
        *err = "task cannot await itself";
        return false;
    }
    Value r;
    if (!vm_sched_await(vm, t, true, &r, err)) {
        return false;
    }
    *result = t->result;
    return true;
}
