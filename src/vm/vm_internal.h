#ifndef BLOW_VM_INTERNAL_H
#define BLOW_VM_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "vm.h"

/* A suspended execution context (main or a task) kept visible to the GC. */
typedef struct VMCtx {
    Value   *stack;
    uint32_t sp;
    uint32_t scap;
    Frame   *frames;
    uint32_t fp;
    uint32_t fcap;
    Handler *handlers;
    uint32_t hcount;
    uint32_t hcap;
    uint32_t steps;
    uint64_t select_deadline;
    Task    *self;
    Task    *wait_for;
} VMCtx;

void     vm_push(VM *vm, Value v);
void    *vm_alloc(VM *vm, size_t size);
Value    vm_pop(VM *vm);
void     vm_push_frame(VM *vm, uint32_t chunk, uint32_t base);
void     vm_handler_push(VM *vm, uint32_t catch_ip);
bool     vm_throw(VM *vm, Value ex, const char **err);
Value    vm_value_str(VM *vm, Value v);
bool     vm_op_bit_binary(OpCode op, Value a, Value b, Value *out,
                          const char **err);
bool     vm_op_bit_not(Value a, Value *out, const char **err);
bool     vm_op_range(VM *vm, Chunk *c, uint32_t min_k, uint32_t max_k,
                     uint32_t name_id, bool *thrown, const char **err);
bool     vm_op_grant(VM *vm, const char **err);
bool     vm_op_call_host(VM *vm, uint32_t name_id, uint32_t argc,
                         const char **err);
bool     vm_op_spawn(VM *vm, uint32_t chunk, uint32_t argc,
                     const char **err);
bool     vm_task_await(VM *vm, Task *t, Value *result, const char **err);
bool     vm_task_enqueue(VM *vm, Task *t);
Task    *vm_task_next(VM *vm);
bool     vm_task_yield(VM *vm);
bool     vm_task_tick(VM *vm);
void     vm_ctx_load(VM *vm, VMCtx *c);
void     vm_task_save(VM *vm, Task *t);
void     vm_task_release(VM *vm, Task *t);
void     vm_task_start(VM *vm, Task *t);
bool     vm_op_thread(VM *vm, uint32_t chunk, uint32_t argc,
                      const char **err);
bool     vm_thread_join(VM *vm, Thread *t, Value *result, const char **err);
void     vm_threads_join_all(VM *vm);
bool     vm_op_dynamic(VM *vm, OpCode op, Chunk *c, uint32_t *ip, Frame *f);
bool     vm_closure_op(VM *vm, OpCode op, Chunk *c, uint32_t *ip, Frame *f,
                       const char **err);
bool     vm_op_call_value(VM *vm, uint32_t argc, const char **err);
bool     vm_op_channel(VM *vm, const char **err);
bool     vm_op_shared(VM *vm, const char **err);
bool     vm_op_atom(VM *vm, const char **err);
bool     vm_shared_method(VM *vm, MethodId m, Value obj, uint32_t argc,
                          Value arg, Value *result, bool *handled,
                          const char **err);
bool     vm_atom_method(VM *vm, MethodId m, Value obj, uint32_t argc,
                        Value arg, Value arg2, Value *result, bool *handled,
                        const char **err);
void     vm_shared_free_all(VM *vm);
void     vm_atom_free_all(VM *vm);
bool     vm_channel_send(Channel *ch, Value v, const char **err);
bool     vm_channel_recv(VM *vm, Channel *ch, Value *out, const char **err);
bool     vm_channel_close(Channel *ch, const char **err);
Value    vm_channel_dequeue(Channel *ch);
Value    vm_channel_adopt(VM *vm, Value v);
bool     vm_channel_try_recv(VM *vm, Channel *ch, Value *out, bool *ready,
                             bool *closed, const char **err);
bool     vm_channel_try_send(Channel *ch, Value v, bool *ready,
                             const char **err);
bool     vm_sharedbuf_attach(VM *vm, SharedBuffer *buf);
void     vm_sharedbuf_free_all(VM *vm);
bool     vm_select(VM *vm, Value list, Value *out, bool *done,
                   const char **err);
void     vm_select_pause(VM *vm);
bool     vm_result_slice(VM *vm, BlowfishValue *in, uint8_t elem, Value *out,
                         const char **err);
Value    vm_slice_read_elem(const uint8_t *p, uint8_t elem);
bool     vm_result_slice_agg(VM *vm, BlowfishValue *in, const char *cls,
                             uint32_t clen, uint32_t size, Value *out,
                             const char **err);
bool     vm_slice_read_agg(VM *vm, GillsGrant *gr, uint32_t idx, Value *out,
                           const char **err);
bool     vm_slice_write_agg(VM *vm, GillsGrant *gr, uint32_t idx, Value src,
                            const char **err);
bool     vm_result_slice_str(VM *vm, BlowfishValue *in, Value *out,
                             const char **err);
bool     vm_slice_read_str(VM *vm, GillsGrant *gr, uint32_t idx, Value *out,
                           const char **err);
bool     vm_slice_write_str(VM *vm, GillsGrant *gr, uint32_t idx, Value src,
                            const char **err);
bool     vm_slice_write_elem(uint8_t *p, uint8_t elem, Value v,
                             const char **err);
bool     vm_op_select(VM *vm, uint32_t argc, uint32_t *ip);
bool     vm_op_device(VM *vm, uint32_t class_id, const char **err);
bool     vm_op_ptr_cast(VM *vm, uint8_t elem, const char **err);
bool     vm_device_get(VM *vm, Map *m, uint32_t name_id, Value *out,
                       bool *handled, const char **err);
bool     vm_device_set(VM *vm, Map *m, uint32_t name_id, Value val,
                       bool *handled, const char **err);
void     vm_channels_free_all(VM *vm);
bool     vm_op_lock_begin(VM *vm, const char **err);
bool     vm_op_lock_end(VM *vm, const char **err);
void     vm_locks_release_above(VM *vm, uint32_t frame);
void     vm_locks_unlock_all(VM *vm);
void     vm_locks_free(VM *vm);
bool     vm_sched_yield_main(VM *vm);
bool     vm_sched_await(VM *vm, Task *target, bool has_target, Value *out,
                        const char **err);
bool     vm_ptr_method(VM *vm, MethodId m, Value obj, uint32_t argc,
                       Value arg, Value *result, bool *handled,
                       const char **err);
bool     vm_slice_method(VM *vm, MethodId m, Value obj, uint32_t argc,
                         Value arg, Value arg2, Value *result, bool *handled,
                         const char **err);
bool     vm_ptr_arith(VM *vm, Value p, int64_t delta, Value *out,
                      const char **err);
bool     vm_special_method(VM *vm, MethodId m, Value obj, uint32_t argc,
                           Value arg, Value arg2, Value *result,
                           bool *handled, const char **err);
bool vm_string_method(VM *vm, MethodId m, Value obj, uint32_t argc,
                      Value arg, Value *result, bool *handled,
                      const char **err);
bool vm_list_method(VM *vm, MethodId m, Value obj, uint32_t argc, Value arg,
                    Value *result, bool *handled, const char **err);
bool vm_join_list(VM *vm, List *l, Value sep, Value *out,
                  const char **err);
uint32_t vm_read_u32(Chunk *c, uint32_t *ip);
bool     vm_do_return(VM *vm, Value result, uint32_t stop_fp, Value *out);
bool     vm_exec(VM *vm, uint32_t stop_fp, Value *result);
bool     vm_runtime_error(VM *vm, const char *msg);
void     vm_out_write(VM *vm, const char *data, size_t len);
void     vm_out_cstr(VM *vm, const char *s);
void     vm_err_write(VM *vm, const char *data, size_t len);
void     vm_err_cstr(VM *vm, const char *s);

void vm_op_list(VM *vm, uint32_t n);
bool vm_op_index(Value obj, Value idx, Value *out, const char **err);
bool vm_op_len(Value o, Value *out, const char **err);

void vm_op_map(VM *vm, uint32_t n);
bool vm_map_get(Map *m, Value key, Value *out);
void vm_map_set(VM *vm, Map *m, Value key, Value val);
void vm_map_rehash(VM *vm, Map *m);
bool vm_op_index_set_stack(VM *vm, const char **err);
bool vm_op_map_at_stack(VM *vm, bool want_key, const char **err);
uint32_t vm_map_visible(Map *m);
bool vm_binary_pop(VM *vm, OpCode op, const char **err);
bool vm_unary_stack(VM *vm, OpCode op, const char **err);
bool vm_add_stack(VM *vm, const char **err);
bool vm_jump_if_false(VM *vm, Frame *f, uint32_t target, const char **err);
bool vm_method_stack(VM *vm, uint32_t method, uint32_t argc,
                     const char **err);
void vm_access(VM *vm, Frame *f, OpCode op, uint32_t slot);

bool vm_collection_op(VM *vm, OpCode op, Chunk *c, uint32_t *ip,
                      const char **err);
bool vm_object_op(VM *vm, OpCode op, Chunk *c, uint32_t *ip,
                  const char **err);
bool vm_index_stack(VM *vm, const char **err);
bool vm_len_stack(VM *vm, const char **err);
void vm_call_stack(VM *vm, uint32_t chunk, uint32_t argc);
void vm_print_stack(VM *vm, uint32_t argc);

bool vm_op_new(VM *vm, uint32_t class_id, uint32_t argc, const char **err);
bool vm_field_get(VM *vm, uint32_t name_id, const char **err);
bool vm_field_set(VM *vm, uint32_t name_id, const char **err);
bool vm_invoke(VM *vm, uint32_t name_id, uint32_t argc, const char **err);
bool vm_invoke_static(VM *vm, uint32_t class_id, uint32_t name_id,
                      uint32_t argc, const char **err);

bool vm_op_new_enum(VM *vm, uint32_t enum_id, uint32_t variant_id,
                    uint32_t argc, const char **err);
bool vm_op_enum_is(VM *vm, uint32_t enum_id, uint32_t variant_id,
                   const char **err);
bool vm_op_enum_arg(VM *vm, uint32_t index, const char **err);

#endif /* BLOW_VM_INTERNAL_H */
