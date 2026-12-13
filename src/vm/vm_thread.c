#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>

#include "vm_internal.h"

typedef struct {
    Thread  *t;
    Program *prog;
    BlowSink out;
    BlowSink err;
} ThreadStart;

static bool primitive(Value v) {
    return v.kind == V_NIL || v.kind == V_BOOL || v.kind == V_INT ||
           v.kind == V_FLOAT;
}

static bool thread_arg(Value v) {
    return primitive(v) || v.kind == V_CHANNEL || v.kind == V_SHARED ||
           v.kind == V_ATOM;
}

static void *thread_main(void *p) {
    ThreadStart *s = (ThreadStart *)p;
    Thread *t = s->t;
    Program *prog = s->prog;
    BlowSink out = s->out;
    BlowSink err = s->err;
    free(s);

    VM vm;
    vm_init(&vm, prog);
    vm.out = out;
    vm.err = err;
    for (uint32_t i = 0; i < t->argc; i++) {
        vm_push(&vm, t->args[i]);
    }
    vm_call_stack(&vm, t->chunk, t->argc);

    Value r;
    if (!vm_exec(&vm, 0, &r)) {
        r = value_nil();
    }
    t->result = r;
    vm_free(&vm);
    return NULL;
}

bool vm_op_thread(VM *vm, uint32_t chunk, uint32_t argc, const char **err) {
    uint32_t start = vm->sp - argc;
    for (uint32_t i = 0; i < argc; i++) {
        if (!thread_arg(vm->stack[start + i])) {
            *err = "thread arguments must be primitive or channels";
            return false;
        }
    }

    Thread *t = (Thread *)vm_alloc(vm, sizeof(Thread));
    t->chunk = chunk;
    t->argc = argc;
    t->joined = false;
    t->result = value_nil();
    if (argc) {
        t->args = (Value *)vm_alloc(vm, argc * sizeof(Value));
        for (uint32_t i = 0; i < argc; i++) {
            t->args[i] = vm->stack[start + i];
        }
    }

    ThreadStart *s = (ThreadStart *)malloc(sizeof(ThreadStart));
    if (!s) {
        *err = "out of memory";
        return false;
    }
    s->t = t;
    s->prog = vm->prog;
    s->out = vm->out;
    s->err = vm->err;
    if (pthread_create(&t->tid, NULL, thread_main, s) != 0) {
        free(s);
        *err = "cannot start thread";
        return false;
    }
    t->started = true;

    vm->sp = start;
    vm_push(vm, value_thread(t));

    if (vm->tcount == vm->tcap) {
        uint32_t cap = vm->tcap ? vm->tcap * 2 : 4;
        Thread **p = (Thread **)realloc(vm->threads, cap * sizeof(Thread *));
        if (p) {
            vm->threads = p;
            vm->tcap = cap;
        }
    }
    if (vm->tcount < vm->tcap) {
        vm->threads[vm->tcount++] = t;
    }
    return true;
}

bool vm_thread_join(VM *vm, Thread *t, Value *result, const char **err) {
    (void)vm;
    if (!t->started) {
        *err = "thread was not started";
        return false;
    }
    if (!t->joined) {
        if (pthread_join(t->tid, NULL) != 0) {
            *err = "thread join failed";
            return false;
        }
        t->joined = true;
    }
    if (!primitive(t->result)) {
        *err = "thread result must be primitive";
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
            t->joined = true;
        }
    }
}
