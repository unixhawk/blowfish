#ifndef BLOW_VALUE_H
#define BLOW_VALUE_H

#ifndef BLOW_PROFILE_MCU
#include <pthread.h>
#endif
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "slice_elem.h"

typedef enum {
    V_NIL,
    V_BOOL,
    V_INT,
    V_FLOAT,
    V_STR,
    V_LIST,
    V_MAP,
    V_ENUM,
    V_PTR,
    V_SLICE,
    V_TASK,
    V_THREAD,
    V_CHANNEL,
    V_SHARED,
    V_ATOM,
    V_FUNC
} ValueKind;

typedef enum {
    ORDER_RELAXED,
    ORDER_ACQUIRE,
    ORDER_RELEASE,
    ORDER_ACQREL,
    ORDER_SEQCST
} MemoryOrder;

typedef struct Channel Channel;
typedef struct Shared Shared;
typedef struct Atom Atom;
typedef struct Closure Closure;
typedef struct SV SV;

typedef struct SharedBuffer SharedBuffer;
typedef struct Task Task;
typedef struct Thread Thread;
typedef struct Frame Frame;
struct Handler;

typedef struct List {
    struct Value *items;
    uint32_t      count;
    uint32_t      cap;
} List;

typedef struct EnumVal EnumVal;

typedef struct Value {
    ValueKind kind;
    union {
        bool    b;
        int64_t i;
        double  f;
        struct { const char *s; uint32_t len; } str;
        List    *list;
        struct Map *map;
        EnumVal *enumv;
        struct { uint32_t grant, offset, gen; uint8_t elem; } ptr;
        struct {
            uint32_t grant;
            uint32_t offset;
            uint32_t len;
            uint32_t gen;
            uint8_t  elem;
        } slice;
        Task    *task;
        Thread  *thread;
        Channel *channel;
        Shared  *shared;
        Atom    *atom;
        Closure *closure;
    } as;
} Value;

struct Closure {
    uint32_t chunk;
    uint32_t count;
    Value   *captures;
};

#ifndef BLOW_PROFILE_MCU
struct Thread {
    pthread_t tid;
    uint32_t  chunk;
    uint32_t  argc;
    Value    *args;
    bool      started;
    bool      joined;
    bool      failed; /* vm_exec failed: join reports an error, not nil */
    Value     result;
};

struct Channel {
    pthread_mutex_t lock;
    pthread_cond_t  not_empty;
    pthread_cond_t  not_full;
    Value          *buf;
    uint32_t        cap;
    uint32_t        count;
    uint32_t        head;
    bool            closed;
};

struct Shared {
    pthread_mutex_t lock;
    SV             *val;
};
#endif

struct Atom {
    ValueKind kind;
    void     *cell;
};

struct Task {
    uint32_t chunk;
    uint32_t argc;
    Value   *args;
    bool     done;
    Value    result;

    bool     started;
    Value   *stack;
    uint32_t sp;
    uint32_t scap;
    Frame   *frames;
    uint32_t fp;
    uint32_t fcap;

    struct Handler *handlers;
    uint32_t hcount;
    uint32_t hcap;
    uint32_t steps;
    uint64_t select_deadline;
};

struct EnumVal {
    uint32_t    enum_name;
    uint32_t    variant_name;
    const char *enum_text;
    const char *variant_text;
    uint32_t    enum_len;
    uint32_t    variant_len;
    int64_t     number;
    uint32_t    count;
    Value      *items;
};

typedef struct MapEntry {
    Value key;
    Value val;
    bool  hidden;
} MapEntry;

typedef struct Map {
    MapEntry *entries;
    uint32_t  count;
    uint32_t  cap;
    /* Open-addressed index for string keys; entries keep insertion order. */
    uint32_t *slots;
    uint32_t  hcap;
} Map;

Value value_nil(void);
Value value_bool(bool b);
Value value_int(int64_t i);
Value value_float(double f);
Value value_str(const char *s, uint32_t len);
Value value_list(List *list);
Value value_map(Map *map);
Value value_enum(EnumVal *enumv);
Value value_ptr(uint32_t grant, uint32_t offset, uint32_t gen,
                uint8_t elem);
Value value_slice(uint32_t grant, uint32_t offset, uint32_t len,
                  uint32_t gen, uint8_t elem);
Value value_task(Task *task);
Value value_thread(Thread *thread);
Value value_channel(Channel *ch);
Value value_shared(Shared *shared);
Value value_atom(Atom *atom);
Value value_closure(Closure *closure);

void value_print(FILE *out, Value v);
bool value_equal(Value a, Value b);
const char *value_kind_name(ValueKind k);

#endif /* BLOW_VALUE_H */
