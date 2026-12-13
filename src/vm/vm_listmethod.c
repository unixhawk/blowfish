#include "vm_internal.h"

static bool list_contains(List *l, Value v, uint32_t *at) {
    for (uint32_t i = 0; i < l->count; i++) {
        if (value_equal(l->items[i], v)) {
            if (at) {
                *at = i;
            }
            return true;
        }
    }
    return false;
}

bool vm_list_method(VM *vm, MethodId m, Value obj, uint32_t argc, Value arg,
                    Value *result, bool *handled, const char **err) {
    *handled = true;
    List *l = obj.as.list;

    switch (m) {
    case M_CONTAINS:
        if (argc != 1) {
            *err = "contains expects one argument";
            return false;
        }
        *result = value_bool(list_contains(l, arg, NULL));
        return true;
    case M_INDEX_OF: {
        if (argc != 1) {
            *err = "index_of expects one argument";
            return false;
        }
        uint32_t at = 0;
        *result = value_int(list_contains(l, arg, &at) ? (int64_t)at : -1);
        return true;
    }
    case M_JOIN:
        if (argc != 1) {
            *err = "join expects one argument";
            return false;
        }
        return vm_join_list(vm, l, arg, result, err);
    case M_REVERSE: {
        if (argc != 0) {
            *err = "reverse expects no arguments";
            return false;
        }
        List *r = (List *)vm_alloc(vm, sizeof(List));
        r->count = l->count;
        r->cap = l->count;
        if (l->count) {
            r->items = (Value *)vm_alloc(vm, l->count * sizeof(Value));
            for (uint32_t i = 0; i < l->count; i++) {
                r->items[i] = l->items[l->count - 1 - i];
            }
        }
        *result = value_list(r);
        return true;
    }
    case M_FIRST:
    case M_LAST:
        if (argc != 0) {
            *err = "method expects no arguments";
            return false;
        }
        if (l->count == 0) {
            *err = "list is empty";
            return false;
        }
        *result = m == M_FIRST ? l->items[0] : l->items[l->count - 1];
        return true;
    default:
        *handled = false;
        return true;
    }
}
