#include <stdio.h>
#include <stdlib.h>

#include "vm_internal.h"

/* Marks a tracked allocation; returns true only the first time. */
static bool mark_ptr(VM *vm, const void *p) {
    if (!p) return false;
    Gills *g = &vm->gills;
    for (uint32_t i = 0; i < g->count; i++) {
        if (g->blocks[i].ptr != p) continue;
        if (g->blocks[i].marked) return false;
        g->blocks[i].marked = true;
        return true;
    }
    return false;
}

static void mark_frames(VM *vm, Frame *frames, uint32_t fp);

static void mark_grant_base(VM *vm, uint32_t id, uint32_t gen) {
    Gills *g = &vm->gills;
    if (id < g->gcount && g->grants[id].alive && g->grants[id].gen == gen)
        mark_ptr(vm, g->grants[id].base);
}

static void mark_value(VM *vm, Value v) {
    switch (v.kind) {
    case V_PTR: mark_grant_base(vm, v.as.ptr.grant, v.as.ptr.gen); break;
    case V_SLICE: {
        mark_grant_base(vm, v.as.slice.grant, v.as.slice.gen);
        Gills *g = &vm->gills;
        if (v.as.slice.grant >= g->gcount) break;
        GillsGrant *gr = &g->grants[v.as.slice.grant];
        if (!gr->alive || gr->gen != v.as.slice.gen || !gr->str_slice) break;
        char **arr = (char **)gr->base;
        for (uint32_t i = 0; i < v.as.slice.len; i++) mark_ptr(vm, arr[i]);
        break;
    }
    case V_STR: mark_ptr(vm, v.as.str.s); break;
    case V_LIST: {
        List *l = v.as.list;
        if (!l || !mark_ptr(vm, l)) {
            break;
        }
        mark_ptr(vm, l->items);
        for (uint32_t i = 0; i < l->count; i++) mark_value(vm, l->items[i]);
        break;
    }
    case V_MAP: {
        Map *m = v.as.map;
        if (!m || !mark_ptr(vm, m)) {
            break;
        }
        mark_ptr(vm, m->entries);
        mark_ptr(vm, m->slots);
        for (uint32_t i = 0; i < m->count; i++) { mark_value(vm, m->entries[i].key); mark_value(vm, m->entries[i].val); }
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
        if (t->started && t->stack) {
            for (uint32_t i = 0; i < t->sp; i++) {
                mark_value(vm, t->stack[i]);
            }
        }
        if (t->frames) {
            mark_frames(vm, t->frames, t->fp);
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

static void mark_frames(VM *vm, Frame *frames, uint32_t fp) {
    for (uint32_t i = 0; i < fp; i++) {
        Frame *f = &frames[i];
        if (!f->captures) continue;
        mark_ptr(vm, f->captures);
        for (uint32_t j = 0; j < f->cap_count; j++)
            mark_value(vm, f->captures[j]);
    }
}

static void mark_roots(VM *vm) {
    for (uint32_t i = 0; i < vm->gcount; i++) {
        mark_value(vm, vm->globals[i]);
    }
    for (uint32_t i = 0; i < vm->sp; i++) {
        mark_value(vm, vm->stack[i]);
    }
    if (vm->frames) mark_frames(vm, vm->frames, vm->fp);
    for (uint32_t i = 0; i < vm->qcount; i++) {
        mark_value(vm, value_task(vm->runq[vm->qhead + i]));
    }
    for (uint32_t i = 0; i < vm->susp_count; i++) {
        VMCtx *c = &vm->susp[i];
        for (uint32_t j = 0; j < c->sp; j++) {
            mark_value(vm, c->stack[j]);
        }
        if (c->frames) mark_frames(vm, c->frames, c->fp);
        if (c->self) mark_value(vm, value_task(c->self));
        if (c->wait_for) mark_value(vm, value_task(c->wait_for));
    }
    for (uint32_t i = 0; i < vm->lcount; i++) {
        mark_value(vm, vm->locks[i].arg);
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
    if (!vm->gc_enabled) return;
    if (vm->gills.count > vm->gc_threshold) {
        vm_gc_collect(vm);
    }
}
