#include <stdio.h>
#include <stdlib.h>

#include "vm_internal.h"

/* Marks a tracked allocation; returns true only the first time. */
static bool mark_ptr(VM *vm, const void *p) {
    if (!p) {
        return false;
    }
    Gills *g = &vm->gills;
    for (uint32_t i = 0; i < g->count; i++) {
        if (g->blocks[i].ptr != p) {
            continue;
        }
        if (g->blocks[i].marked) {
            return false;
        }
        g->blocks[i].marked = true;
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
    case V_TASK: {
        Task *t = v.as.task;
        if (!t || !mark_ptr(vm, t)) {
            break;
        }
        mark_ptr(vm, t->args);
        for (uint32_t i = 0; i < t->argc; i++) {
            mark_value(vm, t->args[i]);
        }
        if (t->done) {
            mark_value(vm, t->result);
        }
        break;
    }
#ifndef BLOW_PROFILE_MCU
    case V_THREAD: {
        Thread *t = v.as.thread;
        if (!t || !mark_ptr(vm, t)) {
            break;
        }
        mark_ptr(vm, t->args);
        if (t->joined) {
            mark_value(vm, t->result);
        }
        break;
    }
#endif
    case V_FUNC: {
        Closure *cl = v.as.closure;
        if (!cl || !mark_ptr(vm, cl)) {
            break;
        }
        mark_ptr(vm, cl->captures);
        for (uint32_t i = 0; i < cl->count; i++) {
            mark_value(vm, cl->captures[i]);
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
    for (uint32_t i = 0; i < vm->qcount; i++) {
        Task *t = vm->runq[vm->qhead + i];
        mark_value(vm, value_task(t));
        if (t->started && t->stack) {
            for (uint32_t j = 0; j < t->sp; j++) {
                mark_value(vm, t->stack[j]);
            }
        }
    }
    if (vm->current_task) {
        mark_value(vm, value_task(vm->current_task));
    }
    for (uint32_t i = 0; i < vm->tcount; i++) {
        mark_value(vm, value_thread(vm->threads[i]));
    }
}

void vm_gc_collect(VM *vm) {
    mark_roots(vm);

    Gills *g = &vm->gills;
    uint32_t keep = 0;
    uint32_t freed = 0;
    size_t live_bytes = 0;
    for (uint32_t i = 0; i < g->count; i++) {
        if (g->blocks[i].marked) {
            g->blocks[i].marked = false;
            live_bytes += g->blocks[i].size;
            g->blocks[keep++] = g->blocks[i];
        } else {
            free(g->blocks[i].ptr);
            freed++;
        }
    }
    g->count = keep;
    g->used = live_bytes;
    vm->gc_freed += freed;
    vm->gc_runs++;
    vm->gc_threshold = keep * 2;
    if (vm->gc_threshold < 1024) {
        vm->gc_threshold = 1024;
    }
#ifndef BLOW_PROFILE_MCU
    if (getenv("BLOW_GC_TRACE")) {
        fprintf(stderr, "[gc] #%u freed=%u live=%u bytes=%zu\n",
                vm->gc_runs, freed, keep, live_bytes);
    }
#endif
}

void vm_maybe_gc(VM *vm) {
    if (vm->gills.count > vm->gc_threshold) {
        vm_gc_collect(vm);
    }
}
