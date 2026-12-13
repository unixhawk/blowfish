#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vm_internal.h"
#include "vm_thread_util.h"

typedef struct {
    Thread  *t;
    Program *prog;
    BlowSink out;
    BlowSink err;
    size_t   limit;
    Gills   *budget;
} ThreadStart;

static bool primitive(Value v) {
    return v.kind == V_NIL || v.kind == V_BOOL || v.kind == V_INT ||
           v.kind == V_FLOAT;
}

static bool thread_arg(Value v) {
    return primitive(v) || v.kind == V_STR || v.kind == V_CHANNEL ||
           v.kind == V_SHARED || v.kind == V_ATOM;
}

static void *thread_main(void *p) {
    ThreadStart *s = (ThreadStart *)p;
    Thread *t = s->t;
    Program *prog = s->prog;
    BlowSink out = s->out;
    BlowSink err = s->err;
    size_t limit = s->limit;
    Gills *budget = s->budget; free(s);
    VM vm;
    vm_init(&vm, prog);
    /* Threads share the root's atomic group counter, so the limit applies to
     * the sum of all live heaps, not to each thread separately. */
    vm.gills.group_used = budget->group_used;
    gills_set_limit(&vm.gills, limit);
    vm.out = out;
    vm.err = err;
    for (uint32_t i = 0; i < t->argc; i++) {
        vm_push(&vm, t->args[i]);
    }
    vm_call_stack(&vm, t->chunk, t->argc);

    Value r = value_nil();
    if (!vm_exec(&vm, 0, &r)) {
        t->failed = true;
        r = value_nil();
    }
    vm_thread_detach_result(t, &r);
    t->result = r;
    vm_free(&vm);
    return NULL;
}

bool vm_op_thread(VM *vm, uint32_t chunk, uint32_t argc, const char **err) {
    uint32_t start = vm->sp - argc;
    Thread *t = (Thread *)vm_alloc(vm, sizeof(Thread));
    t->chunk = chunk; t->argc = argc;
    t->started = false; t->joined = false; t->failed = false;
    t->result = value_nil();
    if (argc) {
        t->args = (Value *)vm_alloc(vm, argc * sizeof(Value));
        for (uint32_t i = 0; i < argc; i++) {
            Value a = vm->stack[start + i];
            if (!thread_arg(a)) {
                vm_thread_args_free(t);
                *err = "thread arguments must be primitive, string, channel, "
                       "Shared or atom";
                return false;
            }
            if (a.kind == V_STR) {
                char *copy = NULL;
                if (!vm_thread_dup_str(a.as.str.s, a.as.str.len, &copy)) {
                    vm_thread_args_free(t);
                    *err = "out of memory";
                    return false;
                }
                a = value_str(copy, a.as.str.len);
            }
            t->args[i] = a;
        }
    }

    ThreadStart *s = (ThreadStart *)malloc(sizeof(ThreadStart));
    if (!s) {
        vm_thread_args_free(t);
        *err = "out of memory";
        return false;
    }
    s->t = t; s->prog = vm->prog;
    s->out = vm->out; s->err = vm->err;
    s->limit = vm->gills.limit;
    s->budget = &vm->gills;
    if (pthread_create(&t->tid, NULL, thread_main, s) != 0) {
        free(s);
        vm_thread_args_free(t);
        *err = "cannot start thread";
        return false;
    }
    t->started = true;

    if (vm->tcount == vm->tcap) {
        uint32_t cap = vm->tcap ? vm->tcap * 2 : 4;
        Thread **p = (Thread **)realloc(vm->threads, cap * sizeof(Thread *));
        if (!p) {
            /* Never leave a live thread untracked. */
            pthread_join(t->tid, NULL);
            t->joined = true;
            vm_thread_drop_result(t);
            vm_thread_args_free(t);
            *err = "cannot track thread";
            return false;
        }
        vm->threads = p;
        vm->tcap = cap;
    }
    vm->threads[vm->tcount++] = t;

    vm->sp = start;
    vm_push(vm, value_thread(t));
    return true;
}

bool vm_thread_join(VM *vm, Thread *t, Value *result, const char **err) {
    if (!t->started) {
        *err = "thread was not started";
        return false;
    }
    if (!t->joined) {
        if (pthread_join(t->tid, NULL) != 0) {
            *err = "thread join failed";
            return false;
        }
        if (t->failed) {
            vm_thread_drop_result(t);
            t->joined = true;
            vm_thread_args_free(t);
            *err = "thread failed";
            return false;
        }
        Value r = vm_thread_take_result(vm, t);
        if (r.kind != V_STR && !primitive(r)) {
            /* Validated before `joined`; drop the stale child pointer. */
            t->result = value_nil();
            t->started = false;
            vm_thread_args_free(t);
            *err = "thread result must be primitive or string";
            return false;
        }
        t->joined = true;
        vm_thread_args_free(t);
        *result = r;
        return true;
    }
    if (t->failed) {
        *err = "thread failed";
        return false;
    }
    *result = t->result;
    return true;
}

void vm_threads_join_all(VM *vm) {
    for (uint32_t i = 0; i < vm->tcount; i++) {
        Thread *t = vm->threads[i];
        if (t->started && !t->joined) {
            pthread_join(t->tid, NULL);
            vm_thread_drop_result(t);
            vm_thread_args_free(t);
            t->joined = true;
        }
    }
}
