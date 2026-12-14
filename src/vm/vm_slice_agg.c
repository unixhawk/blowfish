#include <string.h>

#include "blow.h"
#include "vm_internal.h"

static Value name_str(Program *p, uint32_t id) {
    uint32_t len = 0;
    const char *s = program_name(p, id, &len);
    return value_str(s, len);
}

static uint32_t find_name(Program *p, const char *s, uint32_t len) {
    for (uint32_t i = 0; i < p->name_count; i++) {
        uint32_t nl = 0;
        const char *n = program_name(p, i, &nl);
        if (nl == len && memcmp(n, s, len) == 0) return i;
    }
    return UINT32_MAX;
}

static Value read_class(VM *vm, uint32_t class_id, const uint8_t *base) {
    Program *p = vm->prog;
    uint32_t fc = 0;
    for (uint32_t i = 0; i < p->field_count; i++) {
        if (p->fields[i].class_name == class_id) fc++;
    }
    Map *m = (Map *)vm_alloc(vm, sizeof(Map));
    MapEntry *e = (MapEntry *)vm_alloc(vm, (fc + 1) * sizeof(MapEntry));
    e[0] = (MapEntry){ .key = value_str("__class", 7),
                       .val = value_int(class_id), .hidden = true };
    uint32_t k = 1;
    for (uint32_t i = 0; i < p->field_count; i++) {
        FieldDesc *f = &p->fields[i];
        if (f->class_name != class_id) continue;
        e[k].key = name_str(p, f->field_name);
        if (f->kind == 255) {
            e[k].val = read_class(vm, f->field_class, base + f->offset);
        } else {
            e[k].val = vm_slice_read_elem(base + f->offset, (uint8_t)f->kind);
        }
        e[k].hidden = false;
        k++;
    }
    m->entries = e;
    m->count = k;
    m->cap = k;
    vm_map_rehash(vm, m);
    return value_map(m);
}

static bool write_class(VM *vm, uint32_t class_id, uint8_t *base, Value src,
                        const char **err) {
    if (src.kind != V_MAP) {
        *err = "aggregate slice write expects a class instance";
        return false;
    }
    Program *p = vm->prog;
    for (uint32_t i = 0; i < p->field_count; i++) {
        FieldDesc *f = &p->fields[i];
        if (f->class_name != class_id) continue;
        Value v;
        if (!vm_map_get(src.as.map, name_str(p, f->field_name), &v)) {
            *err = "aggregate slice value is missing a field";
            return false;
        }
        if (f->kind == 255) {
            if (!write_class(vm, f->field_class, base + f->offset, v, err)) {
                return false;
            }
        } else if (!vm_slice_write_elem(base + f->offset,
                                        (uint8_t)f->kind, v, err)) {
            return false;
        }
    }
    return true;
}

bool vm_result_slice_agg(VM *vm, BlowfishValue *in, const char *cls,
                         uint32_t clen, uint32_t size, Value *out,
                         const char **err) {
    uint32_t len = in->as.slice.len;
    bool null_len = !in->as.slice.data && len > 0;
    bool too_big = len > BLOW_MAX_RESULT_SLICE;
    bool no_read = !(in->as.slice.perms & BLOW_PERM_READ);
    bool bad_len = !size || len % size != 0;
    if (null_len || too_big || no_read || bad_len) {
        *err = null_len ? "host returned a null slice pointer with a length"
             : too_big   ? "host returned an oversized slice"
             : no_read   ? "host returned a slice that is not readable"
                         : "host returned an invalid aggregate slice";
        return false;
    }
    if (!cls) {
        *err = "host returned an aggregate slice without a type";
        return false;
    }
    uint32_t name = find_name(vm->prog, cls, clen);
    if (name == UINT32_MAX) {
        *err = "host returned an unknown aggregate type";
        return false;
    }
    uint8_t *copy = (uint8_t *)vm_alloc(vm, (size_t)len + 1);
    if (len) memcpy(copy, in->as.slice.data, len);
    copy[len] = '\0';
    uint32_t id = gills_grant(&vm->gills, "<native result>", 15, copy,
                              (size_t)len, BLOW_PERM_READ);
    vm->gills.grants[id].reserved = true;
    vm->gills.grants[id].agg_name = name;
    vm->gills.grants[id].agg_size = size;
    *out = value_slice(id, 0, len / size, vm->gills.grants[id].gen, 0);
    return true;
}

bool vm_slice_read_agg(VM *vm, GillsGrant *gr, uint32_t idx, Value *out,
                       const char **err) {
    *out = read_class(vm, gr->agg_name, gr->base + idx * gr->agg_size);
    (void)err;
    return true;
}

bool vm_slice_write_agg(VM *vm, GillsGrant *gr, uint32_t idx, Value src,
                        const char **err) {
    return write_class(vm, gr->agg_name, gr->base + idx * gr->agg_size, src,
                       err);
}
