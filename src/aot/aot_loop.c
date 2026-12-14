#include <stdio.h>
#include <string.h>

#include "aot.h"

bool aot_for(Aot *a, AstNode *n) {
    if (n->as.for_.has_second) {
        aot_error(a, n->span, "for with two bindings is not supported");
        return false;
    }
    AstNode *r = &a->ast->nodes[n->as.for_.iterable];
    bool iok = true;
    AotType it = aot_infer(a, n->as.for_.iterable, &iok);
    if (iok && aot_is_list(it)) {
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
        fprintf(a->out, "    for (size_t i%u = 0; i%u < %s.len; i%u++) {\n",
                ix, ix, ls->cname, ix);
        fprintf(a->out, "        %s %s = *(%s *)aot_list_at(&%s, i%u);\n",
                aot_ctype(a, aot_list_elem(it)), s->cname,
                aot_ctype(a, aot_list_elem(it)), ls->cname, ix);
        bool body = aot_block(a, n->as.for_.body);
        fputs("    }\n", a->out);
        aot_restore(a, mark);
        return body;
    }
    if (r->kind != N_RANGE) {
        aot_error(a, n->span, "AOT for supports integer ranges and lists");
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
    bool body = aot_block(a, n->as.for_.body);
    fputs("    }\n", a->out);
    aot_restore(a, mark);
    return body;
}

bool aot_repeat(Aot *a, AstNode *n) {
    fputs("    do {\n", a->out);
    if (!aot_block(a, n->as.repeat.body)) return false;
    AotType t;
    fputs("    } while (!(", a->out);
    if (!aot_expr(a, n->as.repeat.cond, &t)) return false;
    fputs("));\n", a->out);
    return true;
}

static bool arm_body(Aot *a, NodeId body, size_t mark, StrId binding,
                     AotType bind_type) {
    if (binding != BLOW_NONE) {
        if (!aot_declare(a, binding, bind_type)) return false;
    }
    bool ok = aot_block(a, body);
    aot_restore(a, mark);
    return ok;
}

bool aot_match(Aot *a, AstNode *n) {
    bool ok = true;
    AotType st = aot_infer(a, n->as.match.scrutinee, &ok);
    if (!ok || (st != AOT_INT && st != AOT_BOOL && st != AOT_FLOAT &&
                st != AOT_STRING && !aot_is_enum(st))) {
        aot_error(a, n->span, "AOT match supports primitives and enums");
        return false;
    }
    char tmp[24];
    snprintf(tmp, sizeof(tmp), "m%u", a->vcounter++);
    fprintf(a->out, "    %s %s = ", aot_ctype(a, st), tmp);
    AotType t;
    if (!aot_expr(a, n->as.match.scrutinee, &t)) return false;
    fputs(";\n", a->out);

    bool first = true;
    for (uint32_t i = 0; i < n->as.match.arms.count; i++) {
        NodeId aid = a->ast->extra[n->as.match.arms.start + i];
        AstNode *arm = &a->ast->nodes[aid];
        AstNode *pat = &a->ast->nodes[arm->as.match_arm.pattern];
        size_t mark = aot_mark(a);
        if (pat->kind == N_PAT_WILD) {
            fputs(first ? "    {\n" : "    else {\n", a->out);
            if (!arm_body(a, arm->as.match_arm.body, mark, BLOW_NONE, st)) {
                return false;
            }
            fputs("    }\n", a->out);
            return true;
        }
        if (pat->kind == N_PAT_IDENT && aot_is_enum(st)) {
            int64_t tag = 0;
            if (!aot_enum_pattern(a, st, pat, &tag)) return false;
            fputs(first ? "    if (" : "    else if (", a->out);
            fprintf(a->out, "%s == %lld) {\n", tmp, (long long)tag);
            if (!arm_body(a, arm->as.match_arm.body, mark, BLOW_NONE, st)) {
                return false;
            }
            fputs("    }\n", a->out);
            first = false;
            continue;
        }
        if (pat->kind == N_PAT_IDENT) {
            fputs(first ? "    {\n" : "    else {\n", a->out);
            if (!arm_body(a, arm->as.match_arm.body, mark,
                          pat->as.pat_ident.name, st)) {
                return false;
            }
            fputs("    }\n", a->out);
            return true;
        }
        if (pat->kind != N_PAT_LITERAL) {
            aot_error(a, pat->span, "AOT match supports literals and `_`");
            return false;
        }
        fputs(first ? "    if (" : "    else if (", a->out);
        if (st == AOT_STRING) {
            fprintf(a->out, "strcmp(%s, ", tmp);
            if (!aot_expr(a, pat->as.pat_literal.literal, &t)) return false;
            fputs(") == 0", a->out);
        } else {
            fprintf(a->out, "%s == ", tmp);
            if (!aot_expr(a, pat->as.pat_literal.literal, &t)) return false;
        }
        fputs(") {\n", a->out);
        if (!arm_body(a, arm->as.match_arm.body, mark, BLOW_NONE, st)) {
            return false;
        }
        fputs("    }\n", a->out);
        first = false;
    }
    return true;
}
