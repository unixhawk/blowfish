#include <stdio.h>
#include <string.h>

#include "vm_internal.h"

bool vm_op_range(VM *vm, Chunk *c, uint32_t min_k, uint32_t max_k,
                 uint32_t name_id, bool *thrown, const char **err) {
    *thrown = false;
    Value v = vm_pop(vm);
    if (v.kind != V_INT) {
        *err = "range check requires an integer";
        return false;
    }
    Value lo = c->consts[min_k];
    Value hi = c->consts[max_k];
    if (lo.kind != V_INT || hi.kind != V_INT) {
        *err = "range bounds are not integers";
        return false;
    }
    if (v.as.i >= lo.as.i && v.as.i <= hi.as.i) {
        vm_push(vm, v);
        return true;
    }

    uint32_t nlen = 0;
    const char *name = program_name(vm->prog, name_id, &nlen);
    char tmp[128];
    int n = snprintf(tmp, sizeof(tmp), "integer out of range for %.*s: %lld",
                     (int)nlen, name, (long long)v.as.i);
    size_t len = 0;
    if (n > 0) {
        len = (size_t)n < sizeof(tmp) ? (size_t)n : sizeof(tmp) - 1;
    }
    char *s = (char *)vm_alloc(vm, len + 1);
    memcpy(s, tmp, len);
    s[len] = '\0';
    Value ex = value_str(s, (uint32_t)len);
    if (!vm_throw(vm, ex, err)) {
        return false;
    }
    *thrown = true;
    return true;
}
