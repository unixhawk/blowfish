#include <string.h>

#include "vm_internal.h"

static bool method_push(VM *vm, Value obj, Value arg, const char **err) {
    if (obj.kind != V_LIST) {
        *err = "push requires a list";
        return false;
    }
    List *l = obj.as.list;
    if (l->count == l->cap) {
        uint32_t cap = l->cap ? l->cap * 2 : 8;
        Value *items = (Value *)vm_alloc(vm, cap * sizeof(Value));
        if (l->count) {
            memcpy(items, l->items, l->count * sizeof(Value));
        }
        l->items = items;
        l->cap = cap;
    }
    l->items[l->count++] = arg;
    return true;
}

static bool method_call(VM *vm, MethodId m, uint32_t argc, const char **err) {
    if (argc > 1) {
        *err = "too many arguments for collection method";
        return false;
    }

    uint32_t base = vm->sp - argc - 1;
    Value obj = vm->stack[base];
    Value arg = argc == 1 ? vm->stack[base + 1] : value_nil();
    Value result = value_nil();

    if (obj.kind == V_STR) {
        bool handled = false;
        if (!vm_string_method(vm, m, obj, argc, arg, &result, &handled,
                              err)) {
            return false;
        }
        if (handled) {
            vm->sp = base;
            vm_push(vm, result);
            return true;
        }
    }
    if (obj.kind == V_LIST) {
        bool handled = false;
        if (!vm_list_method(vm, m, obj, argc, arg, &result, &handled, err)) {
            return false;
        }
        if (handled) {
            vm->sp = base;
            vm_push(vm, result);
            return true;
        }
    }
    if (obj.kind == V_PTR) {
        bool handled = false;
        if (!vm_ptr_method(vm, m, obj, argc, arg, &result, &handled, err)) {
            return false;
        }
        if (handled) {
            vm->sp = base;
            vm_push(vm, result);
            return true;
        }
    }

    switch (m) {
    case M_PUSH:
        if (argc != 1) {
            *err = "push expects one argument";
            return false;
        }
        if (!method_push(vm, obj, arg, err)) {
            return false;
        }
        result = value_bool(true);
        break;

    case M_POP:
        if (argc != 0) {
            *err = "pop expects no arguments";
            return false;
        }
        if (obj.kind != V_LIST || obj.as.list->count == 0) {
            *err = "pop requires a non-empty list";
            return false;
        }
        result = obj.as.list->items[--obj.as.list->count];
        break;

    case M_LEN:
        if (argc != 0) {
            *err = "len expects no arguments";
            return false;
        }
        if (!vm_op_len(obj, &result, err)) {
            return false;
        }
        break;

    case M_HAS:
    case M_DELETE: {
        if (argc != 1) {
            *err = "method expects one argument";
            return false;
        }
        if (obj.kind != V_MAP) {
            *err = "method requires a map";
            return false;
        }
        Map *map = obj.as.map;
        uint32_t found = map->count;
        for (uint32_t i = 0; i < map->count; i++) {
            if (value_equal(map->entries[i].key, arg)) {
                found = i;
                break;
            }
        }
        if (m == M_HAS) {
            result = value_bool(found != map->count);
        } else if (found == map->count) {
            result = value_bool(false);
        } else {
            for (uint32_t i = found; i + 1 < map->count; i++) {
                map->entries[i] = map->entries[i + 1];
            }
            map->count--;
            result = value_bool(true);
        }
        break;
    }

    case M_KEYS:
    case M_VALUES: {
        if (argc != 0) {
            *err = "method expects no arguments";
            return false;
        }
        if (obj.kind != V_MAP) {
            *err = "method requires a map";
            return false;
        }
        Map *map = obj.as.map;
        uint32_t n = vm_map_visible(map);
        List *l = (List *)vm_alloc(vm, sizeof(List));
        l->count = n;
        l->cap = n;
        if (n) {
            l->items = (Value *)vm_alloc(vm, n * sizeof(Value));
        }
        uint32_t k = 0;
        for (uint32_t i = 0; i < map->count; i++) {
            if (map->entries[i].hidden) {
                continue;
            }
            l->items[k++] = m == M_KEYS ? map->entries[i].key
                                        : map->entries[i].val;
        }
        result = value_list(l);
        break;
    }

    case M_CLEAR:
        if (argc != 0) {
            *err = "clear expects no arguments";
            return false;
        }
        if (obj.kind != V_MAP) {
            *err = "clear requires a map";
            return false;
        }
        obj.as.map->count = 0;
        break;

    default:
        *err = "method is not supported for this value";
        return false;
    }

    vm->sp = base;
    vm_push(vm, result);
    return true;
}

bool vm_method_stack(VM *vm, uint32_t method, uint32_t argc,
                     const char **err) {
    return method_call(vm, (MethodId)method, argc, err);
}
