#ifndef BLOW_VM_H
#define BLOW_VM_H

#include <stdbool.h>
#include <stdio.h>

#include "blow.h"
#include "bytecode.h"
#include "gills.h"

typedef struct {
    const char    *name;
    BlowfishHostFn fn;
    uint32_t       arity;
    uint8_t        ret_elem; /* SliceElem for a slice/ptr result */
    uint32_t       ret_size; /* element stride for aggregate slices */
    const char    *ret_class;
    void          *user;
} BlowHostEntry;

struct Frame {
    uint32_t chunk;
    uint32_t ip;
    uint32_t base;
    Value   *captures;
    uint32_t cap_count;
    bool     closure;
};

typedef void (*BlowWriteFn)(void *user, const char *data, size_t len);

typedef struct {
    BlowWriteFn fn;
    void       *user;
} BlowSink;

typedef struct Handler {
    uint32_t chunk;
    uint32_t frame;
    uint32_t sp;
    uint32_t catch_ip;
} Handler;

typedef struct LockEntry LockEntry;

typedef struct {
    Program *prog;
    Value   *globals;
    uint32_t gcount;

    Value   *stack;
    uint32_t sp;
    uint32_t scap;

    Frame   *frames;
    uint32_t fp;
    uint32_t fcap;

    Handler *handlers;
    uint32_t hcount;
    uint32_t hcap;

    LockEntry *locks;
    uint32_t   lcount;
    uint32_t   lcap;

    const BlowHostEntry *hosts;
    uint32_t             host_count;

    BlowSink out;
    BlowSink err;

    Task   **runq;
    uint32_t qhead;
    uint32_t qcount;
    uint32_t qcap;

    Task *current_task;
    bool  yielded;
    uint32_t quantum;
    uint32_t steps;
    uint64_t select_deadline; /* ms, 0 = not waiting */

    struct VMCtx *susp;
    uint32_t susp_count;
    uint32_t susp_cap;

    bool trace;
    bool reported;

    Thread **threads;
    uint32_t tcount;
    uint32_t tcap;

    Channel **channels;
    uint32_t  ccount;
    uint32_t  ccap;

    Shared **shares;
    uint32_t shcount;
    uint32_t shcap;

    SharedBuffer **sbufs;
    uint32_t sbcount;
    uint32_t sbcap;

    Atom **atoms;
    uint32_t atcount;
    uint32_t atcap;

    Gills gills;

    uint32_t gc_threshold;
    bool     gc_enabled;
    uint32_t gc_runs;
    uint32_t gc_freed;
} VM;

/* SVKind lives in vm_sharedval.h, which itself needs VM; include it after the
 * VM definition so LockEntry can store the locked cell's kind. */
#include "vm_sharedval.h"

struct LockEntry {
    Shared  *shared;
    Value    arg;
    uint32_t frame;
    SVKind   kind;
};

void vm_init(VM *vm, Program *prog);
void vm_free(VM *vm);

/* Runs the main chunk. Returns false on a runtime error. */
bool vm_run(VM *vm);

bool vm_op_binary(OpCode op, Value a, Value b, Value *out, const char **err);
bool vm_op_unary(OpCode op, Value a, Value *out, const char **err);

void vm_maybe_gc(VM *vm);
void vm_gc_collect(VM *vm);

#endif /* BLOW_VM_H */
