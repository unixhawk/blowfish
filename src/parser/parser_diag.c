#include "parser_internal.h"
void diag_here(P *p, const char *code, BlowfishSpan span,
                      const char *fmt, ...) {
    if (p->aborted) {
        return;
    }
    /* Suppress diagnostics from the same offset: recovery must not
     * report the same problem more than once (PRACTICES.md §4). */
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

static bool lexer_error_at(P *p, BlowfishSpan span) {
    if (p->has_last_error && p->last_error_offset == span.offset) {
        p->aborted = true;
        return true;
    }
    p->has_last_error = true;
    p->last_error_offset = span.offset;
    BlowDiagnostic *d =
        diag_add(p->diags, BLOW_SEV_ERROR,
                 p->lx.error.code ? p->lx.error.code : "E0001", span);
    snprintf(d->message, sizeof(d->message), "%s",
             p->lx.error.message ? p->lx.error.message : "lexical error");
    p->errors++;
    p->aborted = true;
    return true;
}

bool check_lexer_error(P *p) {
    if (p->cur.kind != TK_ERROR) {
        return false;
    }
    return lexer_error_at(p, p->cur.span);
}

bool check_lexer_error_token(P *p, Token t) {
    if (t.kind != TK_ERROR || p->aborted) {
        return false;
    }
    return lexer_error_at(p, t.span);
}

