#include "diag.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void diag_list_init(DiagList *list) {
    memset(list, 0, sizeof(*list));
}

void diag_list_free(DiagList *list) {
    free(list->items);
    memset(list, 0, sizeof(*list));
}

BlowDiagnostic *diag_add(DiagList *list, BlowSeverity severity,
                         const char *code, BlowfishSpan primary) {
    if (list->count == list->cap) {
        size_t cap = list->cap ? list->cap * 2 : 8;
        BlowDiagnostic *p = (BlowDiagnostic *)realloc(
            list->items, cap * sizeof(BlowDiagnostic));
        if (!p) {
            fputs("blow: out of memory\n", stderr);
            abort();
        }
        list->items = p;
        list->cap = cap;
    }
    BlowDiagnostic *d = &list->items[list->count++];
    memset(d, 0, sizeof(*d));
    d->severity = severity;
    d->code = code;
    d->primary = primary;
    d->applies = BLOW_APPLY_MANUAL;
    return d;
}
