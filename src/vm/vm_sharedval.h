#ifndef BLOW_VM_SHAREDVAL_H
#define BLOW_VM_SHAREDVAL_H

#include <stdbool.h>
#include <stdint.h>

#include "vm.h"

#ifndef BLOW_PROFILE_MCU
#include <pthread.h>
#include <stdatomic.h>

/* SharedBuffer is the one allocation behind a Shared view. It is reference
 * counted: the Shared value owns one reference, each VM that materialises a
 * slice owns another until that VM is freed. */
struct SharedBuffer {
    uint8_t        *data;
    uint32_t        len; /* bytes */
    uint8_t         elem;
    uint32_t        agg_name;
    uint32_t        agg_size;
    atomic_int      refs;
    pthread_mutex_t lock;
};
#endif

#define SV_MAX_DEPTH 32

typedef enum {
    SV_NIL,
    SV_BOOL,
    SV_INT,
    SV_FLOAT,
    SV_STR,
    SV_LIST,
    SV_MAP,
    SV_SLICE
} SVKind;

struct SV {
    SVKind kind;
    union {
        bool    b;
        int64_t i;
        double  f;
        struct {
            char    *s;
            uint32_t len;
        } str;
        struct {
            SV     **items;
            uint32_t count;
        } list;
        struct {
            char    **keys;
            uint32_t *klens;
            bool     *hidden;
            SV      **vals;
            uint32_t  count;
        } map;
        struct {
            SharedBuffer *buf;
        } slice;
    } as;
};

#ifndef BLOW_PROFILE_MCU
SharedBuffer *shared_buffer_new(const uint8_t *src, uint32_t len,
                                uint8_t elem, uint32_t agg_name,
                                uint32_t agg_size);
void shared_buffer_ref(SharedBuffer *buf);
void shared_buffer_unref(SharedBuffer *buf);
#endif

SV  *sv_from_value(VM *vm, Value v, const char **err);
bool sv_to_value(VM *vm, SV *sv, Value *out, const char **err);
void sv_free(SV *sv);

#endif /* BLOW_VM_SHAREDVAL_H */
