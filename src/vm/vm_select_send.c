#include <pthread.h>
#include <stdlib.h>
#include <string.h>

#include "vm_internal.h"

static bool portable(Value v) {
    return v.kind == V_NIL || v.kind == V_BOOL || v.kind == V_INT ||
           v.kind == V_FLOAT || v.kind == V_STR;
}

static bool dup_str(const char *s, uint32_t len, char **out) {
    char *p = (char *)malloc((size_t)len + 1);
    if (!p) return false;
    if (len) memcpy(p, s, len);
    p[len] = '\0';
    *out = p;
    return true;
}

bool vm_channel_try_send(Channel *ch, Value v, bool *ready,
                         const char **err) {
    *ready = false;
    if (!portable(v)) {
        *err = "channel values must be primitive or string";
        return false;
    }
    pthread_mutex_lock(&ch->lock);
    if (ch->closed) {
        pthread_mutex_unlock(&ch->lock);
        *err = "send on a closed channel";
        return false;
    }
    if (ch->count == ch->cap) {
        pthread_mutex_unlock(&ch->lock);
        return true;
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
    *ready = true;
    return true;
}
