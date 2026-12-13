#include <stdlib.h>
#include <string.h>

#include "vm_internal.h"
#include "vm_thread_util.h"

bool vm_thread_dup_str(const char *s, uint32_t len, char **out) {
    char *p = (char *)malloc((size_t)len + 1);
    if (!p) {
        return false;
    }
    if (len) {
        memcpy(p, s, len);
    }
    p[len] = '\0';
    *out = p;
    return true;
}

/* String arguments are malloc'd copies owned by the parent, because the
 * parent GC does not trace thread argument values. */
void vm_thread_args_free(Thread *t) {
    for (uint32_t i = 0; t->args && i < t->argc; i++) {
        if (t->args[i].kind == V_STR) {
            free((void *)t->args[i].as.str.s);
            t->args[i] = value_nil();
        }
    }
}

void vm_thread_drop_result(Thread *t) {
    if (t->result.kind == V_STR) {
        free((void *)t->result.as.str.s);
    }
    t->result = value_nil();
}

/* Moves a child-heap string result into a malloc copy before vm_free. */
void vm_thread_detach_result(Thread *t, Value *r) {
    if (r->kind != V_STR) {
        return;
    }
    char *copy = NULL;
    if (vm_thread_dup_str(r->as.str.s, r->as.str.len, &copy)) {
        *r = value_str(copy, r->as.str.len);
    } else {
        t->failed = true;
        *r = value_nil();
    }
}

/* Copies a detached string result into the joining VM's heap. */
Value vm_thread_take_result(VM *vm, Thread *t) {
    Value r = t->result;
    if (r.kind != V_STR) {
        return r;
    }
    char *p = (char *)vm_alloc(vm, (size_t)r.as.str.len + 1);
    if (r.as.str.len) {
        memcpy(p, r.as.str.s, r.as.str.len);
    }
    p[r.as.str.len] = '\0';
    free((void *)r.as.str.s);
    t->result = value_str(p, r.as.str.len);
    return t->result;
}
