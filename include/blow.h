#ifndef BLOW_H
#define BLOW_H

#include <stddef.h>
#include <stdint.h>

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

#ifdef __cplusplus
}
#endif

#endif /* BLOW_H */
