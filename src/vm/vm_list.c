#include <string.h>

#include "vm_internal.h"

/* Map lookup that ignores hidden VM bookkeeping entries (the class tag). */
static bool map_get_visible(Map *m, Value key, Value *out) {
    for (uint32_t i = 0; i < m->count; i++) {
        if (!m->entries[i].hidden && value_equal(m->entries[i].key, key)) {
            *out = m->entries[i].val;
            return true;
        }
    }
    return false;
}

void vm_op_list(VM *vm, uint32_t n) {
    List *l = (List *)vm_alloc(vm, sizeof(List));
    l->count = n;
    l->cap = n;
    if (n) {
        l->items = (Value *)vm_alloc(vm, n * sizeof(Value));
    }
    uint32_t start = vm->sp - n;
    for (uint32_t i = 0; i < n; i++) {
        l->items[i] = vm->stack[start + i];
    }
    vm->sp = start;
    vm_push(vm, value_list(l));
}

bool vm_op_index(Value obj, Value idx, Value *out, const char **err) {
    if (obj.kind == V_LIST || obj.kind == V_STR) {
        if (idx.kind != V_INT) {
            *err = "index must be an integer";
            return false;
        }
    }
    if (obj.kind == V_LIST) {
        if (idx.as.i < 0 || (uint64_t)idx.as.i >= obj.as.list->count) {
            *err = "index out of bounds";
            return false;
        }
        *out = obj.as.list->items[idx.as.i];
        return true;
    }
    if (obj.kind == V_STR) {
        if (idx.as.i < 0 || (uint64_t)idx.as.i >= obj.as.str.len) {
            *err = "index out of bounds";
            return false;
        }
        *out = value_int((unsigned char)obj.as.str.s[idx.as.i]);
        return true;
    }
    if (obj.kind == V_MAP) {
        if (!map_get_visible(obj.as.map, idx, out)) {
            *out = value_nil();
        }
        return true;
    }
    *err = "index requires a list, string or map";
    return false;
}

bool vm_index_stack(VM *vm, const char **err) {
    Value idx = vm_pop(vm);
    Value obj = vm_pop(vm);
    Value r;
    if (!vm_op_index(obj, idx, &r, err)) {
        return false;
    }
    vm_push(vm, r);
    return true;
}

bool vm_len_stack(VM *vm, const char **err) {
    Value o = vm_pop(vm);
    Value r;
    if (!vm_op_len(o, &r, err)) {
        return false;
    }
    vm_push(vm, r);
    return true;
}

bool vm_op_len(Value o, Value *out, const char **err) {
    if (o.kind == V_LIST) {
        *out = value_int(o.as.list->count);
        return true;
    }
    if (o.kind == V_STR) {
        *out = value_int(o.as.str.len);
        return true;
    }
    if (o.kind == V_MAP) {
        *out = value_int(vm_map_visible(o.as.map));
        return true;
    }
    *err = "len requires a list, string or map";
    return false;
}
