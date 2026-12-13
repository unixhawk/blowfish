#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vm_internal.h"

typedef struct {
    char  *s;
    size_t n;
    size_t cap;
    uint32_t depth;
} StrBuf;

static void reserve(StrBuf *b, size_t extra) {
    if (b->n + extra <= b->cap) {
        return;
    }
    size_t cap = b->cap ? b->cap : 64;
    while (cap < b->n + extra) {
        cap *= 2;
    }
    char *p = (char *)realloc(b->s, cap);
    if (!p) {
#ifndef BLOW_PROFILE_MCU
        fputs("blow: out of memory\n", stderr);
#endif
        abort();
    }
    b->s = p;
    b->cap = cap;
}

static void add(StrBuf *b, const char *s, size_t n) {
    reserve(b, n);
    memcpy(b->s + b->n, s, n);
    b->n += n;
}

static void addf(StrBuf *b, const char *fmt, ...) {
    char tmp[64];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (n > 0) {
        add(b, tmp, (size_t)n < sizeof(tmp) ? (size_t)n
                                            : sizeof(tmp) - 1);
    }
}

static void add_value(StrBuf *b, Value v) {
    if (b->depth >= 64) {
        add(b, "...", 3);
        return;
    }
    b->depth++;
    switch (v.kind) {
    case V_NIL:
        add(b, "nil", 3);
        break;
    case V_BOOL:
        add(b, v.as.b ? "true" : "false", v.as.b ? 4 : 5);
        break;
    case V_INT:
        addf(b, "%lld", (long long)v.as.i);
        break;
    case V_FLOAT:
        addf(b, "%g", v.as.f);
        break;
    case V_STR:
        add(b, v.as.str.s, v.as.str.len);
        break;
    case V_LIST:
        add(b, "[", 1);
        for (uint32_t i = 0; i < v.as.list->count; i++) {
            if (i) {
                add(b, ", ", 2);
            }
            add_value(b, v.as.list->items[i]);
        }
        add(b, "]", 1);
        break;
    case V_MAP: {
        add(b, "{", 1);
        bool first = true;
        for (uint32_t i = 0; i < v.as.map->count; i++) {
            MapEntry *e = &v.as.map->entries[i];
            if (e->hidden) {
                continue;
            }
            if (!first) {
                add(b, ", ", 2);
            }
            first = false;
            add_value(b, e->key);
            add(b, ": ", 2);
            add_value(b, e->val);
        }
        add(b, "}", 1);
        break;
    }
    case V_PTR:
        addf(b, "ptr<%u:%u>", v.as.ptr.grant, v.as.ptr.offset);
        break;
    case V_SLICE:
        addf(b, "slice<%u:%u+%u>", v.as.slice.grant, v.as.slice.offset,
             v.as.slice.len);
        break;
    case V_TASK:
        addf(b, "task<%u>", v.as.task->chunk);
        break;
#ifdef BLOW_PROFILE_MCU
    case V_THREAD:
        add(b, "thread", 6);
        break;
    case V_CHANNEL:
        add(b, "channel", 7);
        break;
#else
    case V_THREAD:
        addf(b, "thread<%u>", v.as.thread->chunk);
        break;
    case V_CHANNEL:
        addf(b, "channel<%u>", v.as.channel->cap);
        break;
#endif
    case V_SHARED:
        add(b, "shared", 6);
        break;
    case V_ATOM:
        add(b, "atom", 4);
        break;
    case V_FUNC:
        addf(b, "func<%u>", v.as.closure->chunk);
        break;
    case V_ENUM: {
        EnumVal *e = v.as.enumv;
        add(b, e->enum_text, e->enum_len);
        add(b, ".", 1);
        add(b, e->variant_text, e->variant_len);
        if (e->count) {
            add(b, "(", 1);
            for (uint32_t i = 0; i < e->count; i++) {
                if (i) {
                    add(b, ", ", 2);
                }
                add_value(b, e->items[i]);
            }
            add(b, ")", 1);
        }
        break;
    }
    }
    b->depth--;
}

Value vm_value_str(VM *vm, Value v) {
    if (v.kind == V_STR) {
        return v;
    }
    StrBuf b = {0};
    add_value(&b, v);
    char *s = (char *)vm_alloc(vm, b.n ? b.n : 1);
    if (b.n) {
        memcpy(s, b.s, b.n);
    }
    free(b.s);
    return value_str(s, (uint32_t)b.n);
}

bool vm_join_list(VM *vm, List *l, Value sep, Value *out,
                  const char **err) {
    if (sep.kind != V_STR) {
        *err = "join separator must be a string";
        return false;
    }
    StrBuf b = {0};
    for (uint32_t i = 0; i < l->count; i++) {
        if (i) {
            add(&b, sep.as.str.s, sep.as.str.len);
        }
        add_value(&b, l->items[i]);
    }
    char *s = (char *)vm_alloc(vm, b.n ? b.n : 1);
    if (b.n) {
        memcpy(s, b.s, b.n);
    }
    free(b.s);
    *out = value_str(s, (uint32_t)b.n);
    return true;
}
