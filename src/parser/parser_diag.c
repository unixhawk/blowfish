#include "parser_internal.h"
void diag_here(P *p, const char *code, BlowfishSpan span,
                      const char *fmt, ...) {
    if (p->aborted) {
        return;
    }
    /* Suprimă diagnosticele de la același offset: recuperarea nu trebuie să
     * raporteze aceeași problemă de mai multe ori (PRACTICES.md §4). */
    if (p->has_last_error && p->last_error_offset == span.offset) {
        return;
    }
    p->has_last_error = true;
    p->last_error_offset = span.offset;

    BlowDiagnostic *d =
        diag_add(p->diags, BLOW_SEV_ERROR, code, span);
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(d->message, sizeof(d->message), fmt, ap);
    va_end(ap);
    p->errors++;
    if (p->errors >= p->max_errors) {
        p->aborted = true;
    }
}

bool check_lexer_error(P *p) {
    if (p->cur.kind != TK_ERROR) {
        return false;
    }
    BlowDiagnostic *d = diag_add(p->diags, BLOW_SEV_ERROR,
                                 p->lx.error.code ? p->lx.error.code : "E0001",
                                 p->cur.span);
    snprintf(d->message, sizeof(d->message), "%s",
             p->lx.error.message ? p->lx.error.message : "lexical error");
    p->errors++;
    p->aborted = true;
    return true;
}

