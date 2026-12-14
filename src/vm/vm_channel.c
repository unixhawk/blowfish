#include <pthread.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>

#include "vm_internal.h"

#define CHANNEL_MAX_CAP 1048576u

static bool portable(Value v) {
    return v.kind == V_NIL || v.kind == V_BOOL || v.kind == V_INT ||
           v.kind == V_FLOAT || v.kind == V_STR;
}

/* Channel strings live outside both VM heaps: the sender's value is copied
 * into a malloc block owned by the channel, then recv copies it into the
 * receiver's heap before releasing the channel copy. */
static bool dup_str(const char *s, uint32_t len, char **out) {
    char *p = (char *)malloc((size_t)len + 1);
    if (!p) return false;
    if (len) memcpy(p, s, len);
    p[len] = '\0';
    *out = p;
    return true;
}

bool vm_op_channel(VM *vm, const char **err) {
    Value c = vm_pop(vm);
    if (c.kind != V_INT) {
        *err = "channel capacity must be an int";
        return false;
    }
    if (c.as.i < 1 || c.as.i > (int64_t)CHANNEL_MAX_CAP) {
        *err = "channel capacity must be between 1 and 1048576";
        return false;
    }
    uint32_t cap = (uint32_t)c.as.i;

    Channel *ch = (Channel *)malloc(sizeof(Channel));
    if (!ch) {
        *err = "out of memory";
        return false;
    }
    ch->buf = (Value *)calloc(cap, sizeof(Value));
    if (!ch->buf) {
        free(ch);
        *err = "out of memory";
        return false;
    }
    ch->cap = cap;
    ch->count = 0;
    ch->head = 0;
    ch->closed = false;
    pthread_mutex_init(&ch->lock, NULL);
    pthread_cond_init(&ch->not_empty, NULL);
    pthread_cond_init(&ch->not_full, NULL);

    if (vm->ccount == vm->ccap) {
        uint32_t ncap = vm->ccap ? vm->ccap * 2 : 4;
        Channel **p =
            (Channel **)realloc(vm->channels, ncap * sizeof(Channel *));
        if (!p) {
            pthread_mutex_destroy(&ch->lock);
            pthread_cond_destroy(&ch->not_empty);
            pthread_cond_destroy(&ch->not_full);
            free(ch->buf);
            free(ch);
            *err = "out of memory";
            return false;
        }
        vm->channels = p;
        vm->ccap = ncap;
    }
    vm->channels[vm->ccount++] = ch;

    vm_push(vm, value_channel(ch));
    return true;
}

bool vm_channel_send(Channel *ch, Value v, const char **err) {
    if (!portable(v)) {
        *err = "channel values must be primitive or string";
        return false;
    }
    pthread_mutex_lock(&ch->lock);
    while (ch->count == ch->cap && !ch->closed) {
        pthread_cond_wait(&ch->not_full, &ch->lock);
    }
    if (ch->closed) {
        pthread_mutex_unlock(&ch->lock);
        *err = "send on a closed channel";
        return false;
    }
    if (v.kind == V_STR) {
        char *copy = NULL;
        if (!dup_str(v.as.str.s, v.as.str.len, &copy)) {
            pthread_mutex_unlock(&ch->lock);
            *err = "out of memory";
            return false;
        }
        v = value_str(copy, v.as.str.len);
    }
    uint32_t tail = (ch->head + ch->count) % ch->cap;
    ch->buf[tail] = v;
    ch->count++;
    pthread_cond_signal(&ch->not_empty);
    pthread_mutex_unlock(&ch->lock);
    return true;
}

/* Takes one value out of the ring. The caller holds the lock. */
Value vm_channel_dequeue(Channel *ch) {
    Value v = ch->buf[ch->head];
    ch->buf[ch->head] = value_nil();
    ch->head = (ch->head + 1) % ch->cap;
    ch->count--;
    pthread_cond_signal(&ch->not_full);
    return v;
}

/* Moves a channel-owned string into the receiving VM heap. */
Value vm_channel_adopt(VM *vm, Value v) {
    if (v.kind != V_STR) return v;
    char *p = (char *)vm_alloc(vm, (size_t)v.as.str.len + 1);
    if (v.as.str.len) memcpy(p, v.as.str.s, v.as.str.len);
    p[v.as.str.len] = '\0';
    free((void *)v.as.str.s);
    return value_str(p, v.as.str.len);
}

bool vm_channel_recv(VM *vm, Channel *ch, Value *out, const char **err) {
    (void)err;
    pthread_mutex_lock(&ch->lock);
    while (ch->count == 0 && !ch->closed) {
        pthread_cond_wait(&ch->not_empty, &ch->lock);
    }
    if (ch->count == 0) {
        /* Closed and drained: receivers observe nil. */
        pthread_mutex_unlock(&ch->lock);
        *out = value_nil();
        return true;
    }
    Value v = vm_channel_dequeue(ch);
    pthread_mutex_unlock(&ch->lock);
    *out = vm_channel_adopt(vm, v);
    return true;
}

bool vm_channel_close(Channel *ch, const char **err) {
    (void)err;
    pthread_mutex_lock(&ch->lock);
    ch->closed = true;
    pthread_cond_broadcast(&ch->not_empty);
    pthread_cond_broadcast(&ch->not_full);
    pthread_mutex_unlock(&ch->lock);
    return true;
}

void vm_channels_free_all(VM *vm) {
    for (uint32_t i = 0; i < vm->ccount; i++) {
        Channel *ch = vm->channels[i];
        for (uint32_t j = 0; j < ch->count; j++) {
            Value v = ch->buf[(ch->head + j) % ch->cap];
            if (v.kind == V_STR) free((void *)v.as.str.s);
        }
        pthread_mutex_destroy(&ch->lock);
        pthread_cond_destroy(&ch->not_empty);
        pthread_cond_destroy(&ch->not_full);
        free(ch->buf);
        free(ch);
    }
    free(vm->channels);
    vm->channels = NULL;
    vm->ccount = 0;
    vm->ccap = 0;
}
