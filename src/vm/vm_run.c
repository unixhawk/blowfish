#include "vm_internal.h"

#include <stdio.h>
#include <stdlib.h>

bool vm_run(VM *vm, FILE *out) {
    uint32_t main_chunk = vm->prog->main_chunk;
    if (main_chunk == BLOW_NO_CHUNK) {
        return vm_runtime_error("no main chunk");
    }

    Chunk *main = &vm->prog->chunks[main_chunk];
    vm_push_frame(vm, main_chunk, 0);
    for (int i = 0; i < main->local_count; i++) {
        vm_push(vm, value_nil());
    }

    for (;;) {
        vm_maybe_gc(vm);
        Frame *f = &vm->frames[vm->fp - 1];
        Chunk *c = &vm->prog->chunks[f->chunk];

        if (f->ip >= c->count) {
            if (vm_do_return(vm, value_nil())) {
                return true;
            }
            continue;
        }

        OpCode op = (OpCode)c->code[f->ip++];

        if (getenv("BLOW_TRACE")) fprintf(stderr, "[vm] op=%d\n", (int)op);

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
                return vm_runtime_error(err);
            }
            break;
        }
        case OP_SUB:
        case OP_MUL:
        case OP_DIV:
        case OP_MOD:
        case OP_LT:
        case OP_LE:
        case OP_GT:
        case OP_GE:
        case OP_EQ:
        case OP_NE: {
            const char *err = NULL;
            if (!vm_binary_pop(vm, op, &err)) {
                return vm_runtime_error(err);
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
                return vm_runtime_error(err);
            }
            break;
        }
        case OP_INVOKE: {
            uint32_t name = vm_read_u32(c, &f->ip);
            uint32_t argc = vm_read_u32(c, &f->ip);
            const char *err = NULL;
            if (!vm_invoke(vm, name, argc, &err)) {
                return vm_runtime_error(err);
            }
            break;
        }
        case OP_INVOKE_STATIC: {
            uint32_t cls = vm_read_u32(c, &f->ip);
            uint32_t name = vm_read_u32(c, &f->ip);
            uint32_t argc = vm_read_u32(c, &f->ip);
            const char *err = NULL;
            if (!vm_invoke_static(vm, cls, name, argc, &err)) {
                return vm_runtime_error(err);
            }
            break;
        }
        case OP_NEW: {
            uint32_t cls = vm_read_u32(c, &f->ip);
            uint32_t argc = vm_read_u32(c, &f->ip);
            const char *err = NULL;
            if (!vm_op_new(vm, cls, argc, &err)) {
                return vm_runtime_error(err);
            }
            break;
        }
        case OP_FIELD_GET: {
            uint32_t name = vm_read_u32(c, &f->ip);
            const char *err = NULL;
            if (!vm_field_get(vm, name, &err)) {
                return vm_runtime_error(err);
            }
            break;
        }
        case OP_FIELD_SET: {
            uint32_t name = vm_read_u32(c, &f->ip);
            const char *err = NULL;
            if (!vm_field_set(vm, name, &err)) {
                return vm_runtime_error(err);
            }
            break;
        }
        case OP_NEW_ENUM: {
            uint32_t eid = vm_read_u32(c, &f->ip);
            uint32_t vid = vm_read_u32(c, &f->ip);
            uint32_t argc = vm_read_u32(c, &f->ip);
            const char *err = NULL;
            if (!vm_op_new_enum(vm, eid, vid, argc, &err)) {
                return vm_runtime_error(err);
            }
            break;
        }
        case OP_ENUM_IS: {
            uint32_t vid = vm_read_u32(c, &f->ip);
            const char *err = NULL;
            if (!vm_op_enum_is(vm, vid, &err)) {
                return vm_runtime_error(err);
            }
            break;
        }
        case OP_ENUM_ARG: {
            uint32_t idx = vm_read_u32(c, &f->ip);
            const char *err = NULL;
            if (!vm_op_enum_arg(vm, idx, &err)) {
                return vm_runtime_error(err);
            }
            break;
        }
        case OP_NEG:
        case OP_NOT: {
            const char *err = NULL;
            if (!vm_unary_stack(vm, op, &err)) {
                return vm_runtime_error(err);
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
                return vm_runtime_error(err);
            }
            break;
        }
        case OP_CALL: {
            uint32_t chunk = vm_read_u32(c, &f->ip);
            uint32_t argc = vm_read_u32(c, &f->ip);
            vm_call_stack(vm, chunk, argc);
            break;
        }
        case OP_RETURN: {
            Value r = vm_pop(vm);
            if (vm_do_return(vm, r)) {
                return true;
            }
            break;
        }
        case OP_PRINT: {
            uint32_t argc = vm_read_u32(c, &f->ip);
            vm_print_stack(vm, argc, out);
            break;
        }
        case OP_POP:
            (void)vm_pop(vm);
            break;
        case OP_HALT:
            return true;
        }
    }
}
