#include <stdio.h>
#include <string.h>

#include "aot.h"

void aot_emit_try_support(Aot *a) {
    fputs("#include <setjmp.h>\n"
          "typedef struct AotTryFrame { jmp_buf env; struct AotTryFrame *prev; } AotTryFrame;\n"
          "static AotTryFrame *aot_try_top;\n"
          "static const char *aot_error_value;\n"
          "static void aot_throw(const char *m) {\n"
          "    aot_error_value = m;\n"
          "    if (aot_try_top) longjmp(aot_try_top->env, 1);\n"
          "    fprintf(stderr, \"uncaught: %s\\n\", m);\n"
          "    exit(1);\n"
          "}\n\n", a->out);
}

void aot_unwind_to(Aot *a, uint32_t depth) {
    for (uint32_t i = a->ntry; i > depth; i--) {
        fprintf(a->out, "    aot_try_top = %s.prev;\n", a->try_name[i - 1]);
    }
}

void aot_loop_enter(Aot *a) {
    if (a->nloops < 16) a->loop_try[a->nloops++] = a->ntry;
}

void aot_loop_leave(Aot *a) {
    if (a->nloops > 0) a->nloops--;
}

bool aot_throw_stmt(Aot *a, AstNode *n) {
    bool ok = false;
    AotType t = aot_infer(a, n->as.throw_.value, &ok);
    if (!ok || t != AOT_STRING) {
        aot_error(a, n->span, "AOT throw takes a string");
        return false;
    }
    fputs("    aot_throw(", a->out);
    if (!aot_expr(a, n->as.throw_.value, &t)) return false;
    fputs(");\n", a->out);
    return true;
}

bool aot_try_stmt(Aot *a, AstNode *n) {
    if (a->ntry == 16) {
        aot_error(a, n->span, "too many nested try blocks for the AOT core");
        return false;
    }
    size_t mark = aot_mark(a);
    char frame[12];
    snprintf(frame, sizeof(frame), "t%u", a->vcounter++);
    snprintf(a->try_name[a->ntry], sizeof(a->try_name[0]), "%s", frame);
    a->ntry++;

    fprintf(a->out,
            "    {\n        AotTryFrame %s;\n"
            "        %s.prev = aot_try_top;\n"
            "        aot_try_top = &%s;\n"
            "        if (setjmp(%s.env) == 0) {\n",
            frame, frame, frame, frame);
    if (!aot_block(a, n->as.try_.body)) return false;
    fprintf(a->out, "            aot_try_top = %s.prev;\n"
                    "        } else {\n"
                    "            aot_try_top = %s.prev;\n",
            frame, frame);

    a->ntry--;
    AotSym *c = aot_declare(a, n->as.try_.catch_name, AOT_STRING);
    if (!c) return false;
    fprintf(a->out, "            const char *%s = aot_error_value;\n",
            c->cname);
    if (!aot_block(a, n->as.try_.catch_body)) return false;
    fputs("        }\n    }\n", a->out);
    aot_restore(a, mark);
    return true;
}
