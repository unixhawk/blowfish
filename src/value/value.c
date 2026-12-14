#include "value.h"

#include <string.h>

Value value_nil(void) {
    Value v;
    memset(&v, 0, sizeof(v));
    v.kind = V_NIL;
    return v;
}

Value value_bool(bool b) {
    Value v = value_nil();
    v.kind = V_BOOL;
    v.as.b = b;
    return v;
}

Value value_int(int64_t i) {
    Value v = value_nil();
    v.kind = V_INT;
    v.as.i = i;
    return v;
}

Value value_float(double f) {
    Value v = value_nil();
    v.kind = V_FLOAT;
    v.as.f = f;
    return v;
}

Value value_str(const char *s, uint32_t len) {
    Value v = value_nil();
    v.kind = V_STR;
    v.as.str.s = s;
    v.as.str.len = len;
    return v;
}

Value value_list(List *list) {
    Value v = value_nil();
    v.kind = V_LIST;
    v.as.list = list;
    return v;
}

Value value_map(Map *map) {
    Value v = value_nil();
    v.kind = V_MAP;
    v.as.map = map;
    return v;
}

Value value_enum(EnumVal *enumv) {
    Value v = value_nil();
    v.kind = V_ENUM;
    v.as.enumv = enumv;
    return v;
}

Value value_ptr(uint32_t grant, uint32_t offset, uint32_t gen,
                uint8_t elem) {
    Value v = value_nil();
    v.kind = V_PTR;
    v.as.ptr.grant = grant; v.as.ptr.offset = offset;
    v.as.ptr.gen = gen; v.as.ptr.elem = elem;
    return v;
}

Value value_slice(uint32_t grant, uint32_t offset, uint32_t len,
                  uint32_t gen, uint8_t elem) {
    Value v = value_nil();
    v.kind = V_SLICE;
    v.as.slice.grant = grant;
    v.as.slice.offset = offset;
    v.as.slice.len = len;
    v.as.slice.gen = gen;
    v.as.slice.elem = elem;
    return v;
}

Value value_task(Task *task) {
    Value v = value_nil();
    v.kind = V_TASK;
    v.as.task = task;
    return v;
}

Value value_thread(Thread *thread) {
    Value v = value_nil();
    v.kind = V_THREAD;
    v.as.thread = thread;
    return v;
}

Value value_channel(Channel *ch) {
    Value v = value_nil();
    v.kind = V_CHANNEL;
    v.as.channel = ch;
    return v;
}

Value value_shared(Shared *shared) {
    Value v = value_nil();
    v.kind = V_SHARED;
    v.as.shared = shared;
    return v;
}

Value value_atom(Atom *atom) {
    Value v = value_nil();
    v.kind = V_ATOM;
    v.as.atom = atom;
    return v;
}

Value value_closure(Closure *closure) {
    Value v = value_nil();
    v.kind = V_FUNC;
    v.as.closure = closure;
    return v;
}

const char *value_kind_name(ValueKind k) {
    switch (k) {
    case V_NIL: return "nil";
    case V_BOOL: return "bool";
    case V_INT: return "int";
    case V_FLOAT: return "float";
    case V_STR: return "string";
    case V_LIST: return "list";
    case V_MAP: return "map";
    case V_ENUM: return "enum";
    case V_PTR: return "pointer";
    case V_SLICE: return "slice";
    case V_TASK: return "task";
    case V_THREAD: return "thread";
    case V_CHANNEL: return "channel";
    case V_SHARED: return "Shared";
    case V_ATOM: return "atom";
    case V_FUNC: return "func";
    }
    return "?";
}

bool value_equal(Value a, Value b) {
    if (a.kind != b.kind) {
        return false;
    }
    switch (a.kind) {
    case V_NIL: return true;
    case V_BOOL: return a.as.b == b.as.b;
    case V_INT: return a.as.i == b.as.i;
    case V_FLOAT: return a.as.f == b.as.f;
    case V_STR:
        return a.as.str.len == b.as.str.len &&
               memcmp(a.as.str.s, b.as.str.s, a.as.str.len) == 0;
    case V_LIST:
        return a.as.list == b.as.list;
    case V_MAP:
        return a.as.map == b.as.map;
    case V_PTR:
        return a.as.ptr.grant == b.as.ptr.grant &&
               a.as.ptr.offset == b.as.ptr.offset && a.as.ptr.gen == b.as.ptr.gen;
    case V_SLICE:
        return a.as.slice.grant == b.as.slice.grant &&
               a.as.slice.offset == b.as.slice.offset &&
               a.as.slice.len == b.as.slice.len &&
               a.as.slice.gen == b.as.slice.gen && a.as.slice.elem == b.as.slice.elem;
    case V_TASK:
        return a.as.task == b.as.task;
    case V_THREAD:
        return a.as.thread == b.as.thread;
    case V_CHANNEL:
        return a.as.channel == b.as.channel;
    case V_SHARED:
        return a.as.shared == b.as.shared;
    case V_ATOM:
        return a.as.atom == b.as.atom;
    case V_FUNC:
        return a.as.closure == b.as.closure;
    case V_ENUM: {
        EnumVal *x = a.as.enumv;
        EnumVal *y = b.as.enumv;
        if (x->enum_name != y->enum_name ||
            x->variant_name != y->variant_name ||
            x->count != y->count) {
            return false;
        }
        for (uint32_t i = 0; i < x->count; i++) {
            if (!value_equal(x->items[i], y->items[i])) {
                return false;
            }
        }
        return true;
    }
    }
    return false;
}
