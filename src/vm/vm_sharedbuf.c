#include <stdlib.h>
#include <string.h>

#include "vm_internal.h"
#include "vm_sharedval.h"

SharedBuffer *shared_buffer_new(const uint8_t *src, uint32_t len,
                                uint8_t elem, uint32_t agg_name,
                                uint32_t agg_size) {
    SharedBuffer *b = (SharedBuffer *)malloc(sizeof(SharedBuffer));
    if (!b) return NULL;
    b->data = (uint8_t *)malloc(len ? len : 1);
    if (!b->data) {
        free(b);
        return NULL;
    }
    if (len && src) memcpy(b->data, src, len);
    b->len = len;
    b->elem = elem;
    b->agg_name = agg_name;
    b->agg_size = agg_size;
    atomic_init(&b->refs, 1);
    pthread_mutex_init(&b->lock, NULL);
    return b;
}

void shared_buffer_ref(SharedBuffer *buf) {
    atomic_fetch_add_explicit(&buf->refs, 1, memory_order_relaxed);
}

void shared_buffer_unref(SharedBuffer *buf) {
    if (!buf) return;
    if (atomic_fetch_sub_explicit(&buf->refs, 1, memory_order_acq_rel) != 1) {
        return;
    }
    pthread_mutex_destroy(&buf->lock);
    free(buf->data);
    free(buf);
}

bool vm_sharedbuf_attach(VM *vm, SharedBuffer *buf) {
    if (vm->sbcount == vm->sbcap) {
        uint32_t cap = vm->sbcap ? vm->sbcap * 2 : 4;
        SharedBuffer **p = (SharedBuffer **)realloc(
            vm->sbufs, cap * sizeof(SharedBuffer *));
        if (!p) return false;
        vm->sbufs = p;
        vm->sbcap = cap;
    }
    shared_buffer_ref(buf);
    vm->sbufs[vm->sbcount++] = buf;
    return true;
}

void vm_sharedbuf_free_all(VM *vm) {
    for (uint32_t i = 0; i < vm->sbcount; i++) {
        shared_buffer_unref(vm->sbufs[i]);
    }
    free(vm->sbufs);
    vm->sbufs = NULL;
    vm->sbcount = 0;
    vm->sbcap = 0;
}
