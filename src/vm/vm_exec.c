#include "vm_internal.h"
#include <stdio.h>
bool vm_op_immediate(VM *, OpCode, Chunk *, uint32_t *, bool *, const char **);
bool vm_exec(VM *vm, uint32_t stop_fp, Value *result) {
    for (;;) {
        vm_maybe_gc(vm);
        if (vm_task_tick(vm)) return true;
        Frame *f = &vm->frames[vm->fp - 1];
        Chunk *c = &vm->prog->chunks[f->chunk];
        if (f->ip >= c->count) {
            if (vm_do_return(vm, value_nil(), stop_fp, result)) {
                return true;
            }
            continue;
        }

        OpCode op = (OpCode)c->code[f->ip++];
#ifndef BLOW_PROFILE_MCU
        if (vm->trace) fprintf(stderr, "[vm] op=%d\n", (int)op);
#endif

        switch (op) {
        case OP_CONST:
            vm_push(vm, c->consts[vm_read_u32(c, &f->ip)]);
            break;
        case OP_NIL: vm_push(vm, value_nil()); break;
        case OP_TRUE: vm_push(vm, value_bool(true)); break;
        case OP_FALSE: vm_push(vm, value_bool(false)); break;
        case OP_GET_LOCAL:
        case OP_SET_LOCAL:
        case OP_GET_GLOBAL:
        case OP_SET_GLOBAL: {
            uint32_t slot = vm_read_u32(c, &f->ip);
            vm_access(vm, f, op, slot);
            break;
        }
        case OP_ADD: {
            const char *err = NULL;
            if (!vm_add_stack(vm, &err)) {
                return vm_runtime_error(vm, err);
            }
            break;
        }
        case OP_SUB:
        case OP_MUL:
        case OP_DIV:
        case OP_MOD:
        case OP_BAND:
        case OP_BOR:
        case OP_BXOR:
        case OP_SHL:
        case OP_SHR:
        case OP_LT:
        case OP_LE:
        case OP_GT:
        case OP_GE:
        case OP_EQ:
        case OP_NE: {
            const char *err = NULL;
            if (!vm_binary_pop(vm, op, &err)) {
                return vm_runtime_error(vm, err);
            }
            break;
        }
        case OP_LIST:
        case OP_INDEX:
        case OP_LEN:
        case OP_MAP:
        case OP_INDEX_SET:
        case OP_MAP_KEY:
        case OP_MAP_VAL: {
            const char *err = NULL;
            if (!vm_collection_op(vm, op, c, &f->ip, &err)) {
                return vm_runtime_error(vm, err);
            }
            break;
        }
        case OP_INVOKE:
        case OP_INVOKE_STATIC:
        case OP_NEW:
        case OP_FIELD_GET:
        case OP_FIELD_SET:
        case OP_NEW_ENUM:
        case OP_DEVICE:
        case OP_ENUM_IS:
        case OP_ENUM_ARG: {
            const char *err = NULL;
            if (!vm_object_op(vm, op, c, &f->ip, &err)) {
                return vm_runtime_error(vm, err);
            }
            break;
        }
        case OP_NEG:
        case OP_NOT:
        case OP_BNOT: {
            const char *err = NULL;
            if (!vm_unary_stack(vm, op, &err)) {
                return vm_runtime_error(vm, err);
            }
            break;
        }
        case OP_GRANT: {
            const char *err = NULL;
            if (!vm_op_grant(vm, &err)) {
                return vm_runtime_error(vm, err);
            }
            break;
        }
        case OP_PTR_CAST:
        case OP_RANGE:
        case OP_CAST: {
            bool thrown = false;
            const char *err = NULL;
            if (!vm_op_immediate(vm, op, c, &f->ip, &thrown, &err)) {
                return vm_runtime_error(vm, err);
            }
            if (thrown) {
                continue;
            }
            break;
        }
        case OP_JUMP:
            f->ip = vm_read_u32(c, &f->ip);
            break;
        case OP_JUMP_IF_FALSE: {
            uint32_t target = vm_read_u32(c, &f->ip);
            const char *err = NULL;
            if (!vm_jump_if_false(vm, f, target, &err)) {
                return vm_runtime_error(vm, err);
            }
            break;
        }
        case OP_CALL: {
            uint32_t chunk = vm_read_u32(c, &f->ip);
            uint32_t argc = vm_read_u32(c, &f->ip);
            vm_call_stack(vm, chunk, argc);
            break;
        }
        case OP_CALL_HOST: {
            uint32_t name = vm_read_u32(c, &f->ip);
            uint32_t argc = vm_read_u32(c, &f->ip);
            const char *err = NULL;
            if (!vm_op_call_host(vm, name, argc, &err)) {
                return vm_runtime_error(vm, err);
            }
            break;
        }
        case OP_SPAWN:
        case OP_THREAD:
        case OP_CHANNEL:
        case OP_SHARED:
        case OP_ATOM:
        case OP_GET_CAPTURE:
        case OP_CLOSURE:
        case OP_CALL_VALUE:
        case OP_LOCK_BEGIN:
        case OP_LOCK_END:
        case OP_SELECT:
            if (!vm_op_dynamic(vm, op, c, &f->ip, f)) return false;
            if (vm->yielded) return true;
            break;
        case OP_YIELD:
            if (!vm_task_yield(vm)) return false;
            if (vm->yielded) return true;
            break;
        case OP_RETURN: {
            Value r = vm_pop(vm);
            if (vm_do_return(vm, r, stop_fp, result)) return true;
            break;
        }
        case OP_PRINT:
            vm_print_stack(vm, vm_read_u32(c, &f->ip));
            break;
        case OP_POP: (void)vm_pop(vm); break;
        case OP_TRY:
            vm_handler_push(vm, vm_read_u32(c, &f->ip));
            break;
        case OP_END_TRY:
            if (vm->hcount > 0) vm->hcount--;
            break;
        case OP_STR:
            vm_push(vm, vm_value_str(vm, vm_pop(vm)));
            break;
        case OP_THROW: {
            const char *err = NULL;
            if (!vm_throw(vm, vm_pop(vm), &err)) {
                return vm_runtime_error(vm, err);
            }
            continue;
        }
        case OP_HALT:
            if (result) {
                *result = value_nil();
            }
            return true;
        default:
            return vm_runtime_error(vm, "unknown opcode");
        }
    }
}
