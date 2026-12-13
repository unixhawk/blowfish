#ifndef BLOW_VM_THREAD_UTIL_H
#define BLOW_VM_THREAD_UTIL_H

#include <stdbool.h>
#include <stdint.h>

#include "vm.h"

/* Thread argument/result helpers shared by the VM and teardown paths. */
bool vm_thread_dup_str(const char *s, uint32_t len, char **out);
void vm_thread_args_free(Thread *t);
void vm_thread_drop_result(Thread *t);
void vm_thread_detach_result(Thread *t, Value *r);
Value vm_thread_take_result(VM *vm, Thread *t);

#endif /* BLOW_VM_THREAD_UTIL_H */
