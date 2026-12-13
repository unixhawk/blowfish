#include <stdio.h>
#include <stdlib.h>

#include "vm_internal.h"

/* Marks a tracked allocation; returns true only the first time. */
static bool mark_ptr(VM *vm, const void *p) {
    if (!p) {
        return false;
    }
    for (uint32_t i = 0; i < vm->acount; i++) {
        if (vm->allocs[i].ptr != p) {
            continue;
        }
        if (vm->allocs[i].marked) {
            return false;
        }
        vm->allocs[i].marked = true;
        return true;
    }
    return false;
}

static void mark_value(VM *vm, Value v) {
    switch (v.kind) {
    case V_STR:
        mark_ptr(vm, v.as.str.s);
        break;
    case V_LIST: {
        List *l = v.as.list;
        if (!l || !mark_ptr(vm, l)) {
            break;
        }
        mark_ptr(vm, l->items);
        for (uint32_t i = 0; i < l->count; i++) {
            mark_value(vm, l->items[i]);
        }
        break;
    }
    case V_MAP: {
        Map *m = v.as.map;
        if (!m || !mark_ptr(vm, m)) {
            break;
        }
        mark_ptr(vm, m->entries);
        for (uint32_t i = 0; i < m->count; i++) {
            mark_value(vm, m->entries[i].key);
            mark_value(vm, m->entries[i].val);
        }
        break;
    }
    case V_ENUM: {
        EnumVal *e = v.as.enumv;
        if (!e || !mark_ptr(vm, e)) {
            break;
        }
        mark_ptr(vm, e->items);
        for (uint32_t i = 0; i < e->count; i++) {
            mark_value(vm, e->items[i]);
        }
        break;
    }
    default:
        break;
    }
}

static void mark_roots(VM *vm) {
    for (uint32_t i = 0; i < vm->gcount; i++) {
        mark_value(vm, vm->globals[i]);
    }
    for (uint32_t i = 0; i < vm->sp; i++) {
        mark_value(vm, vm->stack[i]);
    }
}

void vm_gc_collect(VM *vm) {
    mark_roots(vm);

    uint32_t keep = 0;
    uint32_t freed = 0;
    for (uint32_t i = 0; i < vm->acount; i++) {
        if (vm->allocs[i].marked) {
            vm->allocs[i].marked = false;
            vm->allocs[keep++] = vm->allocs[i];
        } else {
            free(vm->allocs[i].ptr);
            freed++;
        }
    }
    vm->acount = keep;
    vm->gc_freed += freed;
    vm->gc_runs++;
    vm->gc_threshold = keep * 2;
    if (vm->gc_threshold < 1024) {
        vm->gc_threshold = 1024;
    }
    if (getenv("BLOW_GC_TRACE")) {
        fprintf(stderr, "[gc] #%u freed=%u live=%u\n", vm->gc_runs, freed,
                keep);
    }
}

void vm_maybe_gc(VM *vm) {
    if (vm->acount > vm->gc_threshold) {
        vm_gc_collect(vm);
    }
}
