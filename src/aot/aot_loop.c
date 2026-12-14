#include <stdio.h>
#include <string.h>

#include "aot.h"

bool aot_for(Aot *a, AstNode *n) {
    AstNode *r = &a->ast->nodes[n->as.for_.iterable];
    bool iok = true;
    AotType it = aot_infer(a, n->as.for_.iterable, &iok);
    if (iok && aot_is_list(it)) {
        if (n->as.for_.has_second) {
            aot_error(a, n->span, "list iteration takes one binding");
            return false;
        }
        AstNode *obj = r;
        if (obj->kind != N_IDENT) {
            aot_error(a, n->span, "AOT list iteration requires a local list");
            return false;
        }
        AotSym *ls = aot_find(a, obj->as.ident.name);
        if (!ls) return false;
        size_t mark = aot_mark(a);
        AotSym *s = aot_declare(a, n->as.for_.name, aot_list_elem(it));
        if (!s) return false;
        uint32_t ix = a->vcounter++;
        fprintf(a->out, "    for (size_t i%u = 0; i%u < %s->len; i%u++) {\n",
                ix, ix, ls->cname, ix);
        fprintf(a->out, "        %s %s = *(%s *)aot_list_at(%s, i%u);\n",
                aot_ctype(a, aot_list_elem(it)), s->cname,
                aot_ctype(a, aot_list_elem(it)), ls->cname, ix);
        aot_loop_enter(a);
        bool body = aot_block(a, n->as.for_.body);
        aot_loop_leave(a);
        fputs("    }\n", a->out);
        aot_restore(a, mark);
        return body;
    }
    if (iok && aot_is_map(it)) {
        AstNode *obj = r;
        if (obj->kind != N_IDENT) {
            aot_error(a, n->span, "AOT map iteration requires a local map");
            return false;
        }
        AotSym *ms = aot_find(a, obj->as.ident.name);
        if (!ms) return false;
        size_t mark = aot_mark(a);
        AotType kt = aot_map_key_elem(it);
        AotSym *ks = aot_declare(a, n->as.for_.name, kt);
        AotSym *vs = NULL;
        AotType vt = aot_map_value(it);
        if (n->as.for_.has_second) {
            if (vt == AOT_BAD) {
                aot_error(a, n->span, "unsupported AOT map value type");
                return false;
            }
            vs = aot_declare(a, n->as.for_.name2, vt);
        }
        if (!ks || (n->as.for_.has_second && !vs)) return false;
        uint32_t ix = a->vcounter++;
        fprintf(a->out, "    for (size_t i%u = 0; i%u < %s->len; i%u++) {\n",
                ix, ix, ms->cname, ix);
        if (kt == AOT_INT) {
            fprintf(a->out, "        int64_t %s = %s->keys[i%u].i;\n",
                    ks->cname, ms->cname, ix);
        } else if (kt == AOT_BOOL) {
            fprintf(a->out, "        bool %s = %s->keys[i%u].b;\n",
                    ks->cname, ms->cname, ix);
        } else {
            fprintf(a->out, "        const char *%s = %s->keys[i%u].s;\n",
                    ks->cname, ms->cname, ix);
        }
        if (vs) {
            fprintf(a->out, "        %s %s = *(%s *)aot_map_slot(%s, i%u);\n",
                    aot_ctype(a, vt), vs->cname, aot_ctype(a, vt),
                    ms->cname, ix);
        }
        aot_loop_enter(a);
        bool body = aot_block(a, n->as.for_.body);
        aot_loop_leave(a);
        fputs("    }\n", a->out);
        aot_restore(a, mark);
        return body;
    }
    if (r->kind != N_RANGE) {
        aot_error(a, n->span, "AOT for supports ranges, lists and maps");
        return false;
    }
    if (n->as.for_.has_second) {
        aot_error(a, n->span, "range iteration takes one binding");
        return false;
    }
    bool ok = true;
    AotType lt = aot_infer(a, r->as.range.lo, &ok);
    AotType ht = ok ? aot_infer(a, r->as.range.hi, &ok) : AOT_BAD;
    if (!ok || lt != AOT_INT || ht != AOT_INT) {
        aot_error(a, n->span, "range bounds must be integers");
        return false;
    }
    size_t mark = aot_mark(a);
    AotSym *s = aot_declare(a, n->as.for_.name, AOT_INT);
    if (!s) return false;
    fprintf(a->out, "    for (int64_t %s = ", s->cname);
    AotType t;
    if (!aot_expr(a, r->as.range.lo, &t)) return false;
    fprintf(a->out, "; %s %s ", s->cname, r->as.range.inclusive ? "<=" : "<");
    if (!aot_expr(a, r->as.range.hi, &t)) return false;
    fprintf(a->out, "; %s++) {\n", s->cname);
    aot_loop_enter(a);
    bool body = aot_block(a, n->as.for_.body);
    aot_loop_leave(a);
    fputs("    }\n", a->out);
    aot_restore(a, mark);
    return body;
}

bool aot_repeat(Aot *a, AstNode *n) {
    fputs("    do {\n", a->out);
    aot_loop_enter(a);
    if (!aot_block(a, n->as.repeat.body)) return false;
    aot_loop_leave(a);
    AotType t;
    fputs("    } while (!(", a->out);
    if (!aot_expr(a, n->as.repeat.cond, &t)) return false;
    fputs("));\n", a->out);
    return true;
}
