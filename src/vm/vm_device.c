#include <string.h>

#include "vm_internal.h"

#define PERM_RW 3u

static bool hidden_int(Map *m, const char *key, uint32_t len, int64_t *out) {
    Value k = value_str(key, len);
    for (uint32_t i = 0; i < m->count; i++) {
        if (m->entries[i].hidden && value_equal(m->entries[i].key, k)) {
            if (m->entries[i].val.kind != V_INT) return false;
            *out = m->entries[i].val.as.i;
            return true;
        }
    }
    return false;
}

static uint32_t class_size(Program *p, uint32_t class_id) {
    for (uint32_t i = 0; i < p->field_count; i++) {
        if (p->fields[i].class_name == class_id) return p->fields[i].class_size;
    }
    return 0;
}

static FieldDesc *find_field(Program *p, uint32_t class_id, uint32_t name_id) {
    for (uint32_t i = 0; i < p->field_count; i++) {
        if (p->fields[i].class_name == class_id &&
            p->fields[i].field_name == name_id) {
            return &p->fields[i];
        }
    }
    return NULL;
}

static Value make_device(VM *vm, uint32_t class_id, uint32_t grant,
                         uint32_t offset, uint32_t gen) {
    Map *m = (Map *)vm_alloc(vm, sizeof(Map));
    MapEntry *e = (MapEntry *)vm_alloc(vm, 4 * sizeof(MapEntry));
    e[0] = (MapEntry){ .key = value_str("__class", 7),
                       .val = value_int(class_id), .hidden = true };
    e[1] = (MapEntry){ .key = value_str("__grant", 7),
                       .val = value_int(grant), .hidden = true };
    e[2] = (MapEntry){ .key = value_str("__offset", 8),
                       .val = value_int(offset), .hidden = true };
    e[3] = (MapEntry){ .key = value_str("__gen", 5),
                       .val = value_int(gen), .hidden = true };
    m->entries = e;
    m->count = 4;
    m->cap = 4;
    return value_map(m);
}

bool vm_op_device(VM *vm, uint32_t class_id, const char **err) {
    Value a = vm_pop(vm);
    uint32_t csize = class_size(vm->prog, class_id);
    if (!csize) {
        *err = "device class has no fixed layout";
        return false;
    }
    if (a.kind == V_INT) {
        if (a.as.i <= 0) {
            *err = "device address must be positive";
            return false;
        }
        uint8_t *addr = (uint8_t *)(uintptr_t)a.as.i;
        uint32_t id = gills_grant(&vm->gills, "<device>", 8, addr, csize,
                                  PERM_RW);
        vm->gills.grants[id].reserved = true;
        vm_push(vm, make_device(vm, class_id, id, 0,
                                vm->gills.grants[id].gen));
        return true;
    }
    if (a.kind != V_PTR) {
        *err = "device constructor expects a pointer or address";
        return false;
    }
    Gills *g = &vm->gills;
    if (a.as.ptr.grant >= g->gcount) {
        *err = "device pointer has an invalid grant";
        return false;
    }
    GillsGrant *gr = &g->grants[a.as.ptr.grant];
    if (!gr->alive || gr->gen != a.as.ptr.gen) {
        *err = "device pointer refers to a revoked grant";
        return false;
    }
    if ((uint64_t)a.as.ptr.offset + csize > gr->len) {
        *err = "device view exceeds the granted region";
        return false;
    }
    vm_push(vm, make_device(vm, class_id, a.as.ptr.grant, a.as.ptr.offset,
                            a.as.ptr.gen));
    return true;
}

static bool is_device(Map *m) {
    int64_t probe;
    return hidden_int(m, "__grant", 7, &probe);
}

static GillsGrant *device_grant(VM *vm, Map *m, uint32_t *grant,
                                uint32_t *offset, uint32_t *gen,
                                const char **err) {
    int64_t gid, off, g;
    if (!hidden_int(m, "__grant", 7, &gid) ||
        !hidden_int(m, "__offset", 8, &off) ||
        !hidden_int(m, "__gen", 5, &g)) {
        *err = "device view is missing its grant";
        return NULL;
    }
    if (gid < 0 || (uint64_t)gid >= vm->gills.gcount || off < 0) {
        *err = "device view has an invalid grant";
        return NULL;
    }
    *grant = (uint32_t)gid;
    *offset = (uint32_t)off;
    *gen = (uint32_t)g;
    GillsGrant *gr = &vm->gills.grants[*grant];
    if (!gr->alive || gr->gen != *gen) {
        *err = "device view refers to a revoked grant";
        return NULL;
    }
    return gr;
}

bool vm_device_get(VM *vm, Map *m, uint32_t name_id, Value *out,
                   bool *handled, const char **err) {
    *handled = false;
    int64_t cid;
    if (!is_device(m) || !hidden_int(m, "__class", 7, &cid)) return true;
    uint32_t gid = 0, offset = 0, gen = 0;
    GillsGrant *gr = device_grant(vm, m, &gid, &offset, &gen, err);
    if (!gr) {
        *handled = true;
        return false;
    }
    FieldDesc *f = find_field(vm->prog, (uint32_t)cid, name_id);
    if (!f) {
        *err = "device class has no such field";
        *handled = true;
        return false;
    }
    if ((uint64_t)offset + f->offset + f->size > gr->len) {
        *err = "device field is outside the granted region";
        *handled = true;
        return false;
    }
    *handled = true;
    if (f->kind == 255) {
        *out = make_device(vm, f->field_class, gid, offset + f->offset, gen);
        return true;
    }
    *out = vm_slice_read_elem(gr->base + offset + f->offset, (uint8_t)f->kind);
    return true;
}

bool vm_device_set(VM *vm, Map *m, uint32_t name_id, Value val, bool *handled,
                   const char **err) {
    *handled = false;
    int64_t cid;
    if (!is_device(m) || !hidden_int(m, "__class", 7, &cid)) return true;
    uint32_t gid = 0, offset = 0, gen = 0;
    GillsGrant *gr = device_grant(vm, m, &gid, &offset, &gen, err);
    if (!gr) {
        *handled = true;
        return false;
    }
    FieldDesc *f = find_field(vm->prog, (uint32_t)cid, name_id);
    if (!f) {
        *err = "device class has no such field";
        *handled = true;
        return false;
    }
    if (f->kind == 255) {
        *err = "nested device assignment is not supported";
        *handled = true;
        return false;
    }
    if ((uint64_t)offset + f->offset + f->size > gr->len) {
        *err = "device field is outside the granted region";
        *handled = true;
        return false;
    }
    *handled = true;
    return vm_slice_write_elem(gr->base + offset + f->offset,
                               (uint8_t)f->kind, val, err);
}
