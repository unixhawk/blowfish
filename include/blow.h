#ifndef BLOW_H
#define BLOW_H

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BLOW_VERSION_MAJOR 0
#define BLOW_VERSION_MINOR 1
#define BLOW_VERSION_PATCH 0
#define BLOW_VERSION_STRING "0.1.0"

/* Position in the source. Line and column are 1-based, offset is 0-based. */
typedef struct {
    uint32_t line;
    uint32_t col;
    uint32_t offset;
    uint32_t length;
} BlowfishSpan;

typedef enum {
    BLOW_OK = 0,
    BLOW_ERR_LEX,
    BLOW_ERR_PARSE,
    BLOW_ERR_VERIFY,
    BLOW_ERR_RUNTIME,
    BLOW_ERR_LIMIT,
    BLOW_ERR_HOST,
    BLOW_ERR_NOMEM
} BlowfishStatus;

typedef struct {
    const char  *code;    /* "E0001" */
    BlowfishSpan span;
    const char  *message; /* owned by the VM/lexer */
    const char  *hint;    /* may be NULL */
    const char  *chunk;   /* file name */
} BlowfishError;

typedef struct BlowfishVM BlowfishVM;

typedef struct {
    size_t max_bytes; /* 0 = unlimited; applied to this VM's Gills heap */
    FILE  *out;       /* NULL = stdout */
} BlowfishConfig;

#define BLOW_PERM_READ   1u
#define BLOW_PERM_WRITE  2u
#define BLOW_PERM_DEVICE 4u

typedef struct {
    const char *name;
    void       *base;
    size_t      len;
    uint32_t    perms;
} BlowfishGrant;

BlowfishStatus blow_grant(BlowfishVM *vm, const BlowfishGrant *grant);
BlowfishStatus blow_revoke(BlowfishVM *vm, const char *name);

typedef enum {
    BLOW_VAL_NIL = 0,
    BLOW_VAL_BOOL,
    BLOW_VAL_INT,
    BLOW_VAL_FLOAT,
    BLOW_VAL_STRING,
    BLOW_VAL_SLICE
} BlowfishValueKind;

typedef struct {
    BlowfishValueKind kind;
    union {
        int     b;
        int64_t i;
        double  f;
        struct {
            const char *data; /* NUL-terminated for host arguments */
            uint32_t    len;
        } str;
        struct {
            uint8_t *data; /* argument: grant borrow; result: copy source */
            uint32_t len;
            uint32_t perms; /* BLOW_PERM_* */
        } slice;
    } as;
} BlowfishValue;

/* String arguments are borrowed for the duration of the call. A host may
 * return a borrowed string pointer or its own storage; the VM copies it.
 *
 * A host may also return BLOW_VAL_SLICE. The bytes are copied into VM-owned
 * storage before the call returns, so the pointer is only read during the
 * call and must not be retained; the result is exposed as a slice (perms must
 * include BLOW_PERM_READ and is otherwise informational). A native `slice T`
 * result can be numeric or a fixed-layout class; the sidecar table carries the
 * element kind or field layout. Results longer than BLOW_MAX_RESULT_SLICE, a
 * null pointer with a non-zero length, or a partial element fail the call. */
#define BLOW_MAX_RESULT_SLICE (16u * 1024u * 1024u)

typedef BlowfishStatus (*BlowfishHostFn)(const BlowfishValue *args,
                                         uint32_t argc,
                                         BlowfishValue *result, void *user);

BlowfishStatus blow_register(BlowfishVM *vm, const char *name,
                             BlowfishHostFn fn, uint32_t arity, void *user);

BlowfishVM *blow_vm_new(const BlowfishConfig *cfg);
void        blow_vm_free(BlowfishVM *vm);

/* Compiles and runs one source buffer. The VM keeps its last error until the
 * next call or until it is freed. Globals do not persist between calls yet. */
BlowfishStatus blow_run_source(BlowfishVM *vm, const char *src, size_t len,
                               const char *name);
const BlowfishError *blow_last_error(BlowfishVM *vm);

#ifdef __cplusplus
}
#endif

#endif /* BLOW_H */
