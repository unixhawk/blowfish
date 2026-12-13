#include <string.h>

#include "vm_internal.h"

static uint32_t str_hash(const char *s, uint32_t len) {
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < len; i++) {
        h ^= (uint8_t)s[i];
        h *= 16777619u;
    }
    return h;
}

/* Index entries by string key only. Non-string keys use the linear path, which
 * keeps insertion order and avoids inventing hashes for heap objects. */
void vm_map_rehash(VM *vm, Map *m) {
    uint32_t need = m->count ? m->count * 2 : 8;
    uint32_t hcap = 8;
    while (hcap < need) hcap *= 2;
    uint32_t *slots = (uint32_t *)vm_alloc(vm, hcap * sizeof(uint32_t));
    m->slots = slots;
    m->hcap = hcap;
    for (uint32_t i = 0; i < m->count; i++) {
        Value k = m->entries[i].key;
        if (k.kind != V_STR) continue;
        uint32_t mask = hcap - 1;
        uint32_t h = str_hash(k.as.str.s, k.as.str.len) & mask;
        while (slots[h]) h = (h + 1) & mask;
        slots[h] = i + 1;
    }
}

static bool key_eq(Value a, Value b) {
    return a.kind == V_STR && b.kind == V_STR &&
           a.as.str.len == b.as.str.len &&
           memcmp(a.as.str.s, b.as.str.s, a.as.str.len) == 0;
}

static uint32_t slot_for(Map *m, Value key) {
    uint32_t mask = m->hcap - 1;
    uint32_t h = str_hash(key.as.str.s, key.as.str.len) & mask;
    while (m->slots[h]) {
        MapEntry *e = &m->entries[m->slots[h] - 1];
        if (key_eq(e->key, key)) return h;
        h = (h + 1) & mask;
    }
    return h;
}

bool vm_map_get(Map *m, Value key, Value *out) {
    if (key.kind == V_STR && m->slots && m->hcap) {
        uint32_t mask = m->hcap - 1;
        uint32_t h = str_hash(key.as.str.s, key.as.str.len) & mask;
        for (uint32_t n = 0; n < m->hcap && m->slots[h]; n++) {
            MapEntry *e = &m->entries[m->slots[h] - 1];
            if (key_eq(e->key, key)) {
                *out = e->val;
                return true;
            }
            h = (h + 1) & mask;
        }
        return false;
    }
    for (uint32_t i = 0; i < m->count; i++) {
        if (value_equal(m->entries[i].key, key)) {
            *out = m->entries[i].val;
            return true;
        }
    }
    return false;
}

static void grow_entries(VM *vm, Map *m) {
    if (m->count < m->cap) return;
    uint32_t cap = m->cap ? m->cap * 2 : 8;
    MapEntry *e = (MapEntry *)vm_alloc(vm, cap * sizeof(MapEntry));
    if (m->count) memcpy(e, m->entries, m->count * sizeof(MapEntry));
    m->entries = e;
    m->cap = cap;
}

void vm_map_set(VM *vm, Map *m, Value key, Value val) {
    if (key.kind == V_STR) {
        if (!m->slots) vm_map_rehash(vm, m);
        uint32_t slot = slot_for(m, key);
        if (m->slots[slot]) {
            MapEntry *e = &m->entries[m->slots[slot] - 1];
            if (!e->hidden) e->val = val;
            return;
        }
        grow_entries(vm, m);
        m->entries[m->count].key = key;
        m->entries[m->count].val = val;
        m->entries[m->count].hidden = false;
        m->count++;
        m->slots[slot] = m->count;
        if (m->count * 2 >= m->hcap) vm_map_rehash(vm, m);
        return;
    }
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
    grow_entries(vm, m);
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
