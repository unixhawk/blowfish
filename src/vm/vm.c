#include "vm_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void *xrealloc(void *p, size_t n) {
    void *q = realloc(p, n);
    if (!q) {
        fputs("blow: out of memory\n", stderr);
        abort();
    }
    return q;
}

void vm_init(VM *vm, Program *prog) {
    memset(vm, 0, sizeof(*vm));
    vm->prog = prog;
    vm->gcount = prog->global_count;
    vm->globals = (Value *)xrealloc(NULL, (vm->gcount ? vm->gcount : 1) *
                                              sizeof(Value));
    for (uint32_t i = 0; i < vm->gcount; i++) {
        vm->globals[i] = value_nil();
    }
    vm->gc_threshold = 1024;
}

void vm_free(VM *vm) {
    for (uint32_t i = 0; i < vm->acount; i++) {
        free(vm->allocs[i].ptr);
    }
    free(vm->allocs);
    free(vm->globals);
    free(vm->stack);
    free(vm->frames);
    free(vm->handlers);
    memset(vm, 0, sizeof(*vm));
}

void *vm_alloc(VM *vm, size_t size) {
    void *p = calloc(1, size ? size : 1);
    if (!p) {
        fputs("blow: out of memory\n", stderr);
        abort();
    }
    if (vm->acount == vm->acap) {
        uint32_t cap = vm->acap ? vm->acap * 2 : 16;
        vm->allocs =
            (VmAlloc *)xrealloc(vm->allocs, cap * sizeof(VmAlloc));
        vm->acap = cap;
    }
    vm->allocs[vm->acount].ptr = p;
    vm->allocs[vm->acount].marked = false;
    vm->acount++;
    return p;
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
}

void vm_handler_push(VM *vm, uint32_t catch_ip) {
    if (vm->hcount == vm->hcap) {
        uint32_t cap = vm->hcap ? vm->hcap * 2 : 16;
        vm->handlers =
            (Handler *)xrealloc(vm->handlers, cap * sizeof(Handler));
        vm->hcap = cap;
    }
    Handler *h = &vm->handlers[vm->hcount++];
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
bool vm_do_return(VM *vm, Value result) {
    Frame fr = vm->frames[--vm->fp];
    while (vm->hcount > 0 &&
           vm->handlers[vm->hcount - 1].frame >= vm->fp) {
        vm->hcount--;
    }
    vm->sp = fr.base;
    if (vm->fp == 0) {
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

bool vm_runtime_error(const char *msg) {
    fprintf(stderr, "runtime error: %s\n", msg);
    return false;
}
