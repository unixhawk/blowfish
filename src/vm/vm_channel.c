#include <pthread.h>
#include <stdlib.h>

#include "vm_internal.h"

#define CHANNEL_MAX_CAP 1048576u

static bool portable(Value v) {
    return v.kind == V_NIL || v.kind == V_BOOL || v.kind == V_INT ||
           v.kind == V_FLOAT;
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
        /* Strings would need an owned copy in the receiver's heap. */
        *err = "channel values must be primitive (strings are not copied yet)";
        return false;
    }
    pthread_mutex_lock(&ch->lock);
    while (ch->count == ch->cap) {
        pthread_cond_wait(&ch->not_full, &ch->lock);
    }
    uint32_t tail = (ch->head + ch->count) % ch->cap;
    ch->buf[tail] = v;
    ch->count++;
    pthread_cond_signal(&ch->not_empty);
    pthread_mutex_unlock(&ch->lock);
    return true;
}

bool vm_channel_recv(Channel *ch, Value *out, const char **err) {
    (void)err;
    pthread_mutex_lock(&ch->lock);
    while (ch->count == 0) {
        pthread_cond_wait(&ch->not_empty, &ch->lock);
    }
    *out = ch->buf[ch->head];
    ch->head = (ch->head + 1) % ch->cap;
    ch->count--;
    pthread_cond_signal(&ch->not_full);
    pthread_mutex_unlock(&ch->lock);
    return true;
}

void vm_channels_free_all(VM *vm) {
    for (uint32_t i = 0; i < vm->ccount; i++) {
        Channel *ch = vm->channels[i];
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
