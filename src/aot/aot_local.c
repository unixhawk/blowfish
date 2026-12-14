#include <stdio.h>

#include "aot.h"

/* Class locals in functions containing try live in the arena so the volatile
 * pointer survives a longjmp; the pointee stays ordinary memory. */
bool aot_emit_class_local(Aot *a, AotSym *s, AotType t, NodeId init) {
    fprintf(a->out, "    %s *%s = (%s *)aot_alloc(sizeof *%s);\n",
            aot_ctype(a, t), s->cname, aot_ctype(a, t), s->cname);
    s->is_ptr = true;
    fprintf(a->out, "    *%s = ", s->cname);
    if (init != BLOW_NONE) {
        AotType it;
        if (!aot_expr(a, init, &it)) return false;
    } else {
        fprintf(a->out, "(%s){0}", aot_ctype(a, t));
    }
    fputs(";\n", a->out);
    return true;
}
