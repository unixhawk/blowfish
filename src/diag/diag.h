#ifndef BLOW_DIAG_H
#define BLOW_DIAG_H

#include <stdbool.h>
#include <stddef.h>

#include "blow.h"

typedef enum {
    BLOW_SEV_ERROR,
    BLOW_SEV_WARNING,
    BLOW_SEV_NOTE
} BlowSeverity;

typedef enum {
    BLOW_APPLY_MANUAL,  /* we suggest, but the human decides */
    BLOW_APPLY_MAYBE,   /* probably correct */
    BLOW_APPLY_MACHINE  /* definitely correct, can be applied automatically */
} BlowApplicability;

typedef struct {
    BlowSeverity      severity;
    const char       *code;
    BlowfishSpan      primary;
    BlowfishSpan      secondary[2];
    int               secondary_count;

    char              message[256];
    char              label[128];
    char              help[256];

    bool              has_label;
    bool              has_help;
    BlowApplicability applies;
} BlowDiagnostic;

typedef struct {
    BlowDiagnostic *items;
    size_t          count;
    size_t          cap;
} DiagList;

void diag_list_init(DiagList *list);
void diag_list_free(DiagList *list);

BlowDiagnostic *diag_add(DiagList *list, BlowSeverity severity,
                         const char *code, BlowfishSpan primary);

#endif /* BLOW_DIAG_H */
