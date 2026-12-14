#include <stdlib.h>
#include <string.h>

#include "vm_internal.h"
#include "blow.h"
#include "vm_sharedval.h"

static char *vm_str_copy(VM *vm, const char *s, uint32_t len) {
    char *p = (char *)vm_alloc(vm, (size_t)len + 1);
    if (len) {
        memcpy(p, s, len);
    }
    p[len] = '\0';
    return p;
}

static bool to_value(VM *vm, SV *sv, Value *out, int depth,
                     const char **err) {
    if (depth > SV_MAX_DEPTH) {
        *err = "Shared value is too deep or cyclic";
        return false;
    }
    switch (sv->kind) {
    case SV_NIL:
        *out = value_nil();
        return true;
    case SV_BOOL:
        *out = value_bool(sv->as.b);
        return true;
    case SV_INT:
        *out = value_int(sv->as.i);
        return true;
    case SV_FLOAT:
        *out = value_float(sv->as.f);
        return true;
    case SV_STR:
        *out = value_str(vm_str_copy(vm, sv->as.str.s, sv->as.str.len),
                         sv->as.str.len);
        return true;
    case SV_LIST: {
        uint32_t n = sv->as.list.count;
        List *l = (List *)vm_alloc(vm, sizeof(List));
        l->count = n;
        l->cap = n;
        if (n) {
            l->items = (Value *)vm_alloc(vm, n * sizeof(Value));
        }
        for (uint32_t i = 0; i < n; i++) {
            if (!to_value(vm, sv->as.list.items[i], &l->items[i], depth + 1,
                          err)) {
                return false;
            }
        }
        *out = value_list(l);
        return true;
    }
    case SV_SLICE: {
        SharedBuffer *b = sv->as.slice.buf;
        uint32_t width = b->agg_size ? b->agg_size
                                     : slice_elem_width(b->elem);
        if (b->len % width != 0) {
            *err = "corrupt Shared slice length";
            return false;
        }
        if (!vm_sharedbuf_attach(vm, b)) {
            *err = "out of memory";
            return false;
        }
        uint32_t id = gills_grant(&vm->gills, "<shared>", 8, b->data, b->len,
                                  BLOW_PERM_READ | BLOW_PERM_WRITE);
        vm->gills.grants[id].reserved = true;
        vm->gills.grants[id].shared_lock = &b->lock;
        vm->gills.grants[id].agg_name = b->agg_name;
        vm->gills.grants[id].agg_size = b->agg_size;
        *out = value_slice(id, 0, b->len / width,
                           vm->gills.grants[id].gen, b->elem);
        return true;
    }
    case SV_MAP: {
        uint32_t n = sv->as.map.count;
        Map *m = (Map *)vm_alloc(vm, sizeof(Map));
        m->count = n;
        m->cap = n;
        if (n) {
            m->entries = (MapEntry *)vm_alloc(vm, n * sizeof(MapEntry));
        }
        for (uint32_t i = 0; i < n; i++) {
            MapEntry *e = &m->entries[i];
            e->key = value_str(vm_str_copy(vm, sv->as.map.keys[i],
                                           sv->as.map.klens[i]),
                               sv->as.map.klens[i]);
            e->hidden = sv->as.map.hidden[i];
            if (!to_value(vm, sv->as.map.vals[i], &e->val, depth + 1, err)) {
                return false;
            }
        }
        vm_map_rehash(vm, m);
        *out = value_map(m);
        return true;
    }
    }
    *err = "corrupt Shared value";
    return false;
}

bool sv_to_value(VM *vm, SV *sv, Value *out, const char **err) {
    return to_value(vm, sv, out, 0, err);
}

void sv_free(SV *sv) {
    if (!sv) {
        return;
    }
    if (sv->kind == SV_STR) {
        free(sv->as.str.s);
    } else if (sv->kind == SV_LIST) {
        if (sv->as.list.items) {
            for (uint32_t i = 0; i < sv->as.list.count; i++) {
                sv_free(sv->as.list.items[i]);
            }
            free(sv->as.list.items);
        }
    } else if (sv->kind == SV_SLICE) {
        shared_buffer_unref(sv->as.slice.buf);
    } else if (sv->kind == SV_MAP) {
        /* count is set before the arrays are allocated, so each array may
         * still be NULL after a partial allocation failure. */
        if (sv->as.map.keys) {
            for (uint32_t i = 0; i < sv->as.map.count; i++) {
                free(sv->as.map.keys[i]);
            }
        }
        if (sv->as.map.vals) {
            for (uint32_t i = 0; i < sv->as.map.count; i++) {
                sv_free(sv->as.map.vals[i]);
            }
        }
        free(sv->as.map.keys);
        free(sv->as.map.klens);
        free(sv->as.map.hidden);
        free(sv->as.map.vals);
    }
    free(sv);
}
