#include "vm_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void *xrealloc(void *p, size_t n) {
    void *q = realloc(p, n);
    if (!q) {
#ifndef BLOW_PROFILE_MCU
        fputs("blow: out of memory\n", stderr);
#endif
        abort();
    }
    return q;
}

void vm_init(VM *vm, Program *prog) {
    memset(vm, 0, sizeof(*vm));
    gills_init(&vm->gills);
#ifndef BLOW_PROFILE_MCU
    const char *limit = getenv("BLOW_MAX_BYTES");
    if (limit && *limit) {
        gills_set_limit(&vm->gills, (size_t)strtoull(limit, NULL, 10));
    }
    vm->trace = getenv("BLOW_TRACE") != NULL;
#endif
    vm->prog = prog;
    vm->gcount = prog->global_count;
    vm->globals = (Value *)xrealloc(NULL, (vm->gcount ? vm->gcount : 1) *
                                              sizeof(Value));
    for (uint32_t i = 0; i < vm->gcount; i++) {
        vm->globals[i] = value_nil();
    }
    vm->gc_threshold = 1024;
#ifdef BLOW_PROFILE_MCU
    vm->gc_enabled = false;
#else
    const char *ng = getenv("BLOW_NO_GC");
    vm->gc_enabled = !(ng && *ng && strcmp(ng, "0") != 0);
#endif
    vm->quantum = 1000;
#ifndef BLOW_PROFILE_MCU
    const char *q = getenv("BLOW_QUANTUM");
    if (q && *q) {
        unsigned long v = strtoul(q, NULL, 10);
        if (v >= 16 && v <= 1000000) {
            vm->quantum = (uint32_t)v;
        }
    }
#endif
}

/* Saved task buffers are owned here; loaded vm-> buffers are freed by vm_free.
 * Completed tasks have already released theirs and hold NULL pointers. */
static void free_task_mem(VM *vm, Task *t) {
    if (t->stack && t->stack != vm->stack) free(t->stack);
    if (t->frames && t->frames != vm->frames) free(t->frames);
    if (t->handlers && t->handlers != vm->handlers) free(t->handlers);
    t->stack = NULL;
    t->frames = NULL; t->handlers = NULL;
}
void vm_free(VM *vm) {
    vm_locks_unlock_all(vm);
    vm_threads_join_all(vm);
    vm_sharedbuf_free_all(vm);
    vm_locks_free(vm);
    vm_channels_free_all(vm);
    vm_shared_free_all(vm);
    vm_atom_free_all(vm);
#ifndef BLOW_PROFILE_MCU
    if (getenv("BLOW_MEM_TRACE")) {
        gills_print_stats(&vm->gills, "exit");
    }
#endif
    for (uint32_t i = 0; i < vm->qcount; i++)
        free_task_mem(vm, vm->runq[vm->qhead + i]);
    if (vm->current_task) free_task_mem(vm, vm->current_task);
    gills_free_all(&vm->gills);
    free(vm->globals);
    free(vm->stack);
    free(vm->frames);
    free(vm->handlers);
    free(vm->susp);
    free(vm->runq);
    free(vm->threads);
    memset(vm, 0, sizeof(*vm));
}

void *vm_alloc(VM *vm, size_t size) {
    return gills_alloc(&vm->gills, size);
}

void vm_push(VM *vm, Value v) {
    if (vm->sp == vm->scap) {
        uint32_t cap = vm->scap ? vm->scap * 2 : 64;
        vm->stack = (Value *)xrealloc(vm->stack, cap * sizeof(Value));
        vm->scap = cap;
    }
    vm->stack[vm->sp++] = v;
}

Value vm_pop(VM *vm) {
    if (vm->sp == 0) {
        return value_nil();
    }
    return vm->stack[--vm->sp];
}

void vm_push_frame(VM *vm, uint32_t chunk, uint32_t base) {
    if (vm->fp == vm->fcap) {
        uint32_t cap = vm->fcap ? vm->fcap * 2 : 16;
        vm->frames = (Frame *)xrealloc(vm->frames, cap * sizeof(Frame));
        vm->fcap = cap;
    }
    Frame *f = &vm->frames[vm->fp++];
    f->chunk = chunk;
    f->ip = 0;
    f->base = base;
    f->captures = NULL;
    f->cap_count = 0;
    f->closure = false;
}

void vm_handler_push(VM *vm, uint32_t catch_ip) {
    if (vm->hcount == vm->hcap) {
        uint32_t cap = vm->hcap ? vm->hcap * 2 : 16;
        vm->handlers =
            (Handler *)xrealloc(vm->handlers, cap * sizeof(Handler));
        vm->hcap = cap;
    }
    Handler *h = &vm->handlers[vm->hcount++];
    h->chunk = vm->frames[vm->fp - 1].chunk;
    h->frame = vm->fp - 1;
    h->sp = vm->sp;
    h->catch_ip = catch_ip;
}

uint32_t vm_read_u32(Chunk *c, uint32_t *ip) {
    uint32_t v = (uint32_t)c->code[*ip] |
                 ((uint32_t)c->code[*ip + 1] << 8) |
                 ((uint32_t)c->code[*ip + 2] << 16) |
                 ((uint32_t)c->code[*ip + 3] << 24);
    *ip += 4;
    return v;
}

/* Returns true if the program has finished. */
bool vm_do_return(VM *vm, Value result, uint32_t stop_fp, Value *out) {
    Frame fr = vm->frames[--vm->fp];
    while (vm->hcount > 0 &&
           vm->handlers[vm->hcount - 1].frame >= vm->fp) {
        vm->hcount--;
    }
    vm->sp = fr.closure ? fr.base - 1 : fr.base;
    if (vm->fp == stop_fp) {
        if (out) {
            *out = result;
        }
        return true;
    }
    vm_push(vm, result);
    return false;
}

void vm_access(VM *vm, Frame *f, OpCode op, uint32_t slot) {
    switch (op) {
    case OP_GET_LOCAL:
        vm_push(vm, vm->stack[f->base + slot]);
        break;
    case OP_SET_LOCAL:
        vm->stack[f->base + slot] = vm_pop(vm);
        break;
    case OP_GET_GLOBAL:
        vm_push(vm, vm->globals[slot]);
        break;
    case OP_SET_GLOBAL:
        vm->globals[slot] = vm_pop(vm);
        break;
    default:
        break;
    }
}

bool vm_jump_if_false(VM *vm, Frame *f, uint32_t target, const char **err) {
    Value cond = vm_pop(vm);
    if (cond.kind != V_BOOL) {
        *err = "condition is not a bool";
        return false;
    }
    if (!cond.as.b) {
        f->ip = target;
    }
    return true;
}

bool vm_runtime_error(VM *vm, const char *msg) {
    if (vm->reported) {
        return false;
    }
    vm->reported = true;
    vm_err_cstr(vm, "runtime error: ");
    vm_err_cstr(vm, msg);
    vm_err_cstr(vm, "\n");
    return false;
}
