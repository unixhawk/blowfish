#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vm_internal.h"

typedef struct {
    Thread  *t;
    Program *prog;
    BlowSink out;
    BlowSink err;
    size_t   limit;
} ThreadStart;

static bool primitive(Value v) {
    return v.kind == V_NIL || v.kind == V_BOOL || v.kind == V_INT ||
           v.kind == V_FLOAT;
}

static bool thread_arg(Value v) {
    return primitive(v) || v.kind == V_STR || v.kind == V_CHANNEL ||
           v.kind == V_SHARED || v.kind == V_ATOM;
}

static bool dup_str(const char *s, uint32_t len, char **out) {
    char *p = (char *)malloc((size_t)len + 1);
    if (!p) return false;
    if (len) memcpy(p, s, len);
    p[len] = '\0';
    *out = p;
    return true;
}

/* String arguments are malloc'd copies owned by the parent, because the
 * parent GC does not trace thread argument values. */
static void args_free(Thread *t) {
    for (uint32_t i = 0; t->args && i < t->argc; i++) {
        if (t->args[i].kind == V_STR) {
            free((void *)t->args[i].as.str.s);
            t->args[i] = value_nil();
        }
    }
}

static void drop_result(Thread *t) {
    if (t->result.kind == V_STR) free((void *)t->result.as.str.s);
    t->result = value_nil();
}

static void *thread_main(void *p) {
    ThreadStart *s = (ThreadStart *)p;
    Thread *t = s->t;
    Program *prog = s->prog;
    BlowSink out = s->out;
    BlowSink err = s->err;
    size_t limit = s->limit; free(s);
    VM vm;
    vm_init(&vm, prog);
    gills_set_limit(&vm.gills, limit); /* inherit the parent's byte budget */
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
    if (r.kind == V_STR) {
        /* Detach the result from the child heap before vm_free. */
        char *copy = NULL;
        bool ok = dup_str(r.as.str.s, r.as.str.len, &copy);
        r = ok ? value_str(copy, r.as.str.len) : value_nil();
    }
    t->result = r;
    vm_free(&vm);
    return NULL;
}

bool vm_op_thread(VM *vm, uint32_t chunk, uint32_t argc, const char **err) {
    uint32_t start = vm->sp - argc;
    Thread *t = (Thread *)vm_alloc(vm, sizeof(Thread));
    t->chunk = chunk; t->argc = argc;
    t->started = false; t->joined = false; t->result = value_nil();
    if (argc) {
        t->args = (Value *)vm_alloc(vm, argc * sizeof(Value));
        for (uint32_t i = 0; i < argc; i++) {
            Value a = vm->stack[start + i];
            if (!thread_arg(a)) {
                args_free(t);
                *err = "thread arguments must be primitive, string, channel, "
                       "Shared or atom";
                return false;
            }
            if (a.kind == V_STR) {
                char *copy = NULL;
                if (!dup_str(a.as.str.s, a.as.str.len, &copy)) {
                    args_free(t);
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
        args_free(t);
        *err = "out of memory";
        return false;
    }
    s->t = t; s->prog = vm->prog;
    s->out = vm->out; s->err = vm->err;
    s->limit = vm->gills.limit;
    if (pthread_create(&t->tid, NULL, thread_main, s) != 0) {
        free(s);
        args_free(t);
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
            drop_result(t);
            args_free(t);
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
        Value r = t->result;
        if (r.kind == V_STR) {
            /* Copy into this heap before freeing the detached child copy. */
            char *p = (char *)vm_alloc(vm, (size_t)r.as.str.len + 1);
            if (r.as.str.len) memcpy(p, r.as.str.s, r.as.str.len);
            p[r.as.str.len] = '\0';
            free((void *)r.as.str.s);
            t->result = value_str(p, r.as.str.len);
            t->joined = true;
            args_free(t);
            *result = t->result;
            return true;
        }
        if (!primitive(r)) {
            /* Validated before `joined`; drop the stale child pointer. */
            t->result = value_nil();
            t->started = false;
            args_free(t);
            *err = "thread result must be primitive or string";
            return false;
        }
        t->joined = true;
        args_free(t);
        *result = r;
        return true;
    }
    *result = t->result;
    return true;
}

void vm_threads_join_all(VM *vm) {
    for (uint32_t i = 0; i < vm->tcount; i++) {
        Thread *t = vm->threads[i];
        if (t->started && !t->joined) {
            pthread_join(t->tid, NULL);
            drop_result(t);
            args_free(t);
            t->joined = true;
        }
    }
}
