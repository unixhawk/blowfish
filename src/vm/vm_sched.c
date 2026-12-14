#include <stdlib.h>

#include "vm_internal.h"

static void ctx_save(VM *vm, VMCtx *c) {
    c->stack = vm->stack;
    c->sp = vm->sp;
    c->scap = vm->scap;
    c->frames = vm->frames;
    c->fp = vm->fp;
    c->fcap = vm->fcap;
    c->handlers = vm->handlers;
    c->hcount = vm->hcount;
    c->hcap = vm->hcap;
    c->steps = vm->steps;
    c->select_deadline = vm->select_deadline;
    c->self = vm->current_task;
    c->wait_for = NULL;
}

void vm_ctx_load(VM *vm, VMCtx *c) {
    vm->stack = c->stack;
    vm->sp = c->sp;
    vm->scap = c->scap;
    vm->frames = c->frames;
    vm->fp = c->fp;
    vm->fcap = c->fcap;
    vm->handlers = c->handlers;
    vm->hcount = c->hcount;
    vm->hcap = c->hcap;
    vm->steps = c->steps;
    vm->select_deadline = c->select_deadline;
}

static void susp_push(VM *vm, VMCtx *c) {
    if (vm->susp_count == vm->susp_cap) {
        uint32_t cap = vm->susp_cap ? vm->susp_cap * 2 : 8;
        VMCtx *p = (VMCtx *)realloc(vm->susp, cap * sizeof(VMCtx));
        if (!p) {
            abort();
        }
        vm->susp = p;
        vm->susp_cap = cap;
    }
    vm->susp[vm->susp_count++] = *c;
}

static void susp_pop(VM *vm, VMCtx *c) {
    if (vm->susp_count > 0) {
        *c = vm->susp[--vm->susp_count];
    }
}

static bool task_step(VM *vm, Task *t, const char **err) {
    if (!t->started) {
        vm_task_start(vm, t);
    } else {
        VMCtx c = {t->stack, t->sp, t->scap, t->frames, t->fp, t->fcap,
                   t->handlers, t->hcount, t->hcap, t->steps,
                   t->select_deadline, t, NULL};
        vm_ctx_load(vm, &c);
        t->stack = NULL;
        t->frames = NULL;
        t->handlers = NULL;
    }
    vm->current_task = t;
    vm->yielded = false;

    Value r;
    if (!vm_exec(vm, 0, &r)) {
        vm_task_release(vm, t);
        vm->current_task = NULL;
        *err = "task failed";
        return false;
    }
    if (vm->yielded) {
        vm_task_save(vm, t);
        vm->current_task = NULL;
        if (!vm_task_enqueue(vm, t)) {
            vm_task_release(vm, t);
            *err = "out of memory";
            return false;
        }
        return true;
    }
    t->done = true;
    t->result = r;
    vm_task_release(vm, t);
    vm->current_task = NULL;
    return true;
}

bool vm_sched_await(VM *vm, Task *target, bool has_target, Value *out,
                    const char **err) {
    VMCtx caller;
    ctx_save(vm, &caller);
    caller.wait_for = has_target ? target : NULL;
    Task *caller_task = vm->current_task;
    Task *goal = has_target ? target : NULL;
    susp_push(vm, &caller);

    for (;;) {
        if (has_target && target->done) {
            break;
        }
        Task *t = vm_task_next(vm);
        if (!t) {
            susp_pop(vm, &caller);
            vm_ctx_load(vm, &caller);
            vm->current_task = caller_task;
            *err = "deadlock: no runnable task";
            return false;
        }
        if (!has_target && !goal) {
            goal = t;
        }
        if (!task_step(vm, t, err)) {
            susp_pop(vm, &caller);
            vm_ctx_load(vm, &caller);
            vm->current_task = caller_task;
            return false;
        }
        if (!has_target && goal->done) {
            break;
        }
    }

    susp_pop(vm, &caller);
    vm_ctx_load(vm, &caller);
    vm->current_task = caller_task;
    vm->yielded = false;
    if (out) {
        *out = has_target ? target->result : value_nil();
    }
    return true;
}

bool vm_sched_yield_main(VM *vm) {
    VMCtx caller;
    ctx_save(vm, &caller);
    Task *caller_task = vm->current_task;
    susp_push(vm, &caller);
    Task *t = vm_task_next(vm);
    if (t) {
        const char *err = NULL;
        if (!task_step(vm, t, &err)) {
            susp_pop(vm, &caller);
            vm_ctx_load(vm, &caller);
            vm->current_task = caller_task;
            return vm_runtime_error(vm, err);
        }
    }
    susp_pop(vm, &caller);
    vm_ctx_load(vm, &caller);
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
