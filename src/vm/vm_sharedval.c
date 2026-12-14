#include <stdlib.h>
#include <string.h>

#include "vm_internal.h"
#include "vm_sharedval.h"

#define SV_MAX_BYTES (16u * 1024u * 1024u)

static SV *slice_from_value(VM *vm, Value v, SV *sv, const char **err) {
    const Gills *g = &vm->gills;
    uint32_t grant = v.kind == V_PTR ? v.as.ptr.grant : v.as.slice.grant;
    uint32_t offset = v.kind == V_PTR ? v.as.ptr.offset : v.as.slice.offset;
    uint32_t gen = v.kind == V_PTR ? v.as.ptr.gen : v.as.slice.gen;
    if (grant >= g->gcount || !g->grants[grant].alive ||
        g->grants[grant].gen != gen) {
        *err = "Shared pointer refers to a revoked grant";
        return NULL;
    }
    const GillsGrant *gr = &g->grants[grant];
    if (v.kind == V_SLICE && gr->str_slice) {
        *err = "Shared cannot copy a string slice";
        return NULL;
    }
    uint64_t bytes = v.kind == V_PTR
                         ? (uint64_t)(gr->len - offset)
                         : (uint64_t)v.as.slice.len *
                               (gr->agg_size ? gr->agg_size
                                             : slice_elem_width(v.as.slice.elem));
    if (offset > gr->len || bytes > gr->len - offset) {
        *err = "Shared pointer is outside the granted region";
        return NULL;
    }
    if (bytes > SV_MAX_BYTES) {
        *err = "Shared pointer is too large to copy";
        return NULL;
    }
    sv->kind = SV_SLICE;
    sv->as.slice.buf = shared_buffer_new(
        gr->base + offset, (uint32_t)bytes,
        v.kind == V_PTR ? SLICE_U8 : v.as.slice.elem,
        v.kind == V_PTR ? UINT32_MAX : gr->agg_name, gr->agg_size);
    if (!sv->as.slice.buf) {
        *err = "out of memory";
        return NULL;
    }
    return sv;
}

static SV *from_value(VM *vm, Value v, int depth, const char **err) {
    if (depth > SV_MAX_DEPTH) {
        *err = "Shared value is too deep or cyclic";
        return NULL;
    }
    SV *sv = (SV *)calloc(1, sizeof(SV));
    if (!sv) {
        *err = "out of memory";
        return NULL;
    }
    switch (v.kind) {
    case V_NIL:
        sv->kind = SV_NIL;
        return sv;
    case V_BOOL:
        sv->kind = SV_BOOL;
        sv->as.b = v.as.b;
        return sv;
    case V_INT:
        sv->kind = SV_INT;
        sv->as.i = v.as.i;
        return sv;
    case V_FLOAT:
        sv->kind = SV_FLOAT;
        sv->as.f = v.as.f;
        return sv;
    case V_STR: {
        sv->kind = SV_STR;
        sv->as.str.len = v.as.str.len;
        sv->as.str.s = (char *)malloc(v.as.str.len ? v.as.str.len : 1);
        if (!sv->as.str.s) {
            free(sv);
            *err = "out of memory";
            return NULL;
        }
        if (v.as.str.len) {
            memcpy(sv->as.str.s, v.as.str.s, v.as.str.len);
        }
        return sv;
    }
    case V_LIST: {
        List *l = v.as.list;
        sv->kind = SV_LIST;
        sv->as.list.count = l->count;
        sv->as.list.items = (SV **)calloc(l->count ? l->count : 1,
                                          sizeof(SV *));
        if (!sv->as.list.items) {
            free(sv);
            *err = "out of memory";
            return NULL;
        }
        for (uint32_t i = 0; i < l->count; i++) {
            sv->as.list.items[i] = from_value(vm, l->items[i], depth + 1, err);
            if (!sv->as.list.items[i]) {
                sv_free(sv);
                return NULL;
            }
        }
        return sv;
    }
    case V_MAP: {
        Map *m = v.as.map;
        uint32_t n = m->count;
        sv->kind = SV_MAP;
        sv->as.map.count = n;
        sv->as.map.keys = (char **)calloc(n ? n : 1, sizeof(char *));
        sv->as.map.klens = (uint32_t *)calloc(n ? n : 1, sizeof(uint32_t));
        sv->as.map.hidden = (bool *)calloc(n ? n : 1, sizeof(bool));
        sv->as.map.vals = (SV **)calloc(n ? n : 1, sizeof(SV *));
        if (!sv->as.map.keys || !sv->as.map.klens ||
            !sv->as.map.hidden || !sv->as.map.vals) {
            sv_free(sv);
            *err = "out of memory";
            return NULL;
        }
        for (uint32_t i = 0; i < n; i++) {
            Value k = m->entries[i].key;
            if (k.kind != V_STR) {
                sv_free(sv);
                *err = "Shared maps require string keys";
                return NULL;
            }
            sv->as.map.klens[i] = k.as.str.len;
            sv->as.map.keys[i] = (char *)malloc(k.as.str.len ? k.as.str.len
                                                             : 1);
            if (!sv->as.map.keys[i]) {
                sv_free(sv);
                *err = "out of memory";
                return NULL;
            }
            if (k.as.str.len) {
                memcpy(sv->as.map.keys[i], k.as.str.s, k.as.str.len);
            }
            sv->as.map.hidden[i] = m->entries[i].hidden;
            sv->as.map.vals[i] =
                from_value(vm, m->entries[i].val, depth + 1, err);
            if (!sv->as.map.vals[i]) {
                sv_free(sv);
                return NULL;
            }
        }
        return sv;
    }
    case V_PTR:
    case V_SLICE:
        if (!slice_from_value(vm, v, sv, err)) {
            free(sv);
            return NULL;
        }
        return sv;
    case V_CHANNEL:
    case V_SHARED:
    case V_ATOM:
    case V_TASK:
    case V_THREAD:
    case V_FUNC:
    case V_ENUM:
    default:
        free(sv);
        *err = "Shared supports primitives, strings, lists, maps and views";
        return NULL;
    }
}

SV *sv_from_value(VM *vm, Value v, const char **err) {
    return from_value(vm, v, 0, err);
}
