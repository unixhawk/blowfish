#include <string.h>

#include "vm_internal.h"

bool vm_map_get(Map *m, Value key, Value *out) {
    for (uint32_t i = 0; i < m->count; i++) {
        if (value_equal(m->entries[i].key, key)) {
            *out = m->entries[i].val;
            return true;
        }
    }
    return false;
}

void vm_map_set(VM *vm, Map *m, Value key, Value val) {
    for (uint32_t i = 0; i < m->count; i++) {
        if (value_equal(m->entries[i].key, key)) {
            if (m->entries[i].hidden) {
                /* Reserved VM marker (class tag); never user-writable. */
                return;
            }
            m->entries[i].val = val;
            return;
        }
    }
    if (m->count == m->cap) {
        uint32_t cap = m->cap ? m->cap * 2 : 8;
        MapEntry *e = (MapEntry *)vm_alloc(vm, cap * sizeof(MapEntry));
        if (m->count) {
            memcpy(e, m->entries, m->count * sizeof(MapEntry));
        }
        m->entries = e;
        m->cap = cap;
    }
    m->entries[m->count].key = key;
    m->entries[m->count].val = val;
    m->entries[m->count].hidden = false;
    m->count++;
}

uint32_t vm_map_visible(Map *m) {
    uint32_t n = 0;
    for (uint32_t i = 0; i < m->count; i++) {
        if (!m->entries[i].hidden) {
            n++;
        }
    }
    return n;
}

void vm_op_map(VM *vm, uint32_t n) {
    Map *m = (Map *)vm_alloc(vm, sizeof(Map));
    uint32_t start = vm->sp - 2 * n;
    for (uint32_t i = 0; i < n; i++) {
        vm_map_set(vm, m, vm->stack[start + 2 * i],
                   vm->stack[start + 2 * i + 1]);
    }
    vm->sp = start;
    vm_push(vm, value_map(m));
}

bool vm_op_index_set_stack(VM *vm, const char **err) {
    Value val = vm_pop(vm);
    Value key = vm_pop(vm);
    Value obj = vm_pop(vm);

    if (obj.kind == V_LIST) {
        if (key.kind != V_INT) {
            *err = "list index must be an integer";
            return false;
        }
        if (key.as.i < 0 || (uint64_t)key.as.i >= obj.as.list->count) {
            *err = "index out of bounds";
            return false;
        }
        obj.as.list->items[key.as.i] = val;
        return true;
    }
    if (obj.kind == V_MAP) {
        vm_map_set(vm, obj.as.map, key, val);
        return true;
    }
    *err = "index assignment requires a list or map";
    return false;
}

bool vm_op_map_at_stack(VM *vm, bool want_key, const char **err) {
    Value idx = vm_pop(vm);
    Value m = vm_pop(vm);
    if (idx.kind != V_INT || m.kind != V_MAP) {
        *err = "map iteration requires an integer index";
        return false;
    }
    if (idx.as.i < 0) {
        *err = "index out of bounds";
        return false;
    }
    uint64_t seen = 0;
    for (uint32_t i = 0; i < m.as.map->count; i++) {
        MapEntry *e = &m.as.map->entries[i];
        if (e->hidden) {
            continue;
        }
        if (seen++ == (uint64_t)idx.as.i) {
            vm_push(vm, want_key ? e->key : e->val);
            return true;
        }
    }
    *err = "index out of bounds";
    return false;
}
