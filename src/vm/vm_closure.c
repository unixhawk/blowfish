#include "vm_internal.h"

bool vm_closure_op(VM *vm, OpCode op, Chunk *c, uint32_t *ip, Frame *f,
                   const char **err) {
    switch (op) {
    case OP_GET_CAPTURE: {
        uint32_t idx = vm_read_u32(c, ip);
        if (!f->captures || idx >= f->cap_count) {
            *err = "capture out of range";
            return false;
        }
        vm_push(vm, f->captures[idx]);
        return true;
    }
    case OP_CLOSURE: {
        uint32_t chunk = vm_read_u32(c, ip);
        uint32_t count = vm_read_u32(c, ip);
        Closure *cl = (Closure *)vm_alloc(vm, sizeof(Closure));
        cl->chunk = chunk;
        cl->count = count;
        cl->captures = NULL;
        if (count) {
            cl->captures = (Value *)vm_alloc(vm, count * sizeof(Value));
        }
        for (uint32_t i = 0; i < count; i++) {
            uint32_t slot = vm_read_u32(c, ip);
            if (f->base + slot >= vm->sp) {
                *err = "capture slot out of range";
                return false;
            }
            cl->captures[i] = vm->stack[f->base + slot];
        }
        vm_push(vm, value_closure(cl));
        return true;
    }
    case OP_CALL_VALUE: {
        uint32_t argc = vm_read_u32(c, ip);
        if (vm->sp < argc + 1) {
            *err = "missing callable value";
            return false;
        }
        Value fv = vm->stack[vm->sp - argc - 1];
        if (fv.kind != V_FUNC) {
            *err = "value is not callable";
            return false;
        }
        Closure *cl = fv.as.closure;
        Chunk *callee = &vm->prog->chunks[cl->chunk];
        if ((uint32_t)callee->arity != argc) {
            *err = "wrong number of arguments for closure";
            return false;
        }
        uint32_t base = vm->sp - argc;
        while (vm->sp < base + (uint32_t)callee->local_count) {
            vm_push(vm, value_nil());
        }
        vm_push_frame(vm, cl->chunk, base);
        Frame *nf = &vm->frames[vm->fp - 1];
        nf->captures = cl->captures;
        nf->cap_count = cl->count;
        nf->closure = true;
        return true;
    }
    default:
        *err = "bad closure opcode";
        return false;
    }
}
