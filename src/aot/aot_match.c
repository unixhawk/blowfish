#include <stdio.h>

#include "aot.h"

static bool arm_body(Aot *a, NodeId body, size_t mark, StrId binding,
                     AotType bind_type, const char *init) {
    if (binding != BLOW_NONE) {
        AotSym *s = aot_declare(a, binding, bind_type);
        if (!s) return false;
        if (init) {
            fprintf(a->out, "        %s %s = %s;\n",
                    aot_ctype(a, bind_type), s->cname, init);
        }
    }
    bool ok = aot_block(a, body);
    aot_restore(a, mark);
    return ok;
}

static void tag_expr(Aot *a, AotType st, const char *tmp, char *buf,
                     size_t n) {
    if (aot_is_payload_enum(a, st)) {
        snprintf(buf, n, "%s.tag", tmp);
    } else {
        snprintf(buf, n, "%s", tmp);
    }
}

static bool variant_arm(Aot *a, AstNode *arm, AotType st, const char *tmp,
                        const char *tag, bool first, size_t mark) {
    AstNode *pat = &a->ast->nodes[arm->as.match_arm.pattern];
    AotEnum *e = aot_enum(a, st);
    if (!e) {
        aot_error(a, pat->span, "variant pattern requires an enum");
        return false;
    }
    int vi = aot_enum_variant(e, pat->as.pat_variant.name);
    if (vi < 0) {
        aot_error(a, pat->span, "unknown enum variant in match");
        return false;
    }
    if (!e->has_payload[vi]) {
        aot_error(a, pat->span, "enum variant has no payload");
        return false;
    }
    if (pat->as.pat_variant.args.count != 1) {
        aot_error(a, pat->span, "AOT match binds exactly one payload");
        return false;
    }

    NodeId subid = a->ast->extra[pat->as.pat_variant.args.start];
    AstNode *sub = &a->ast->nodes[subid];
    char init[64];
    AotType pt = e->ptype[vi];
    snprintf(init, sizeof(init), "%s.%s", tmp, aot_enum_payload_field(pt));

    fputs(first ? "    if (" : "    else if (", a->out);
    fprintf(a->out, "%s == %lld) {\n", tag, (long long)e->tag[vi]);
    bool ok;
    if (sub->kind == N_PAT_IDENT) {
        ok = arm_body(a, arm->as.match_arm.body, mark,
                      sub->as.pat_ident.name, pt, init);
    } else if (sub->kind == N_PAT_WILD) {
        ok = arm_body(a, arm->as.match_arm.body, mark, BLOW_NONE, pt, NULL);
    } else {
        aot_error(a, sub->span, "AOT matches only a name or `_` payload");
        return false;
    }
    fputs("    }\n", a->out);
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
    char tag[40];
    snprintf(tmp, sizeof(tmp), "m%u", a->vcounter++);
    tag_expr(a, st, tmp, tag, sizeof(tag));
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
            if (!arm_body(a, arm->as.match_arm.body, mark, BLOW_NONE, st,
                          NULL)) {
                return false;
            }
            fputs("    }\n", a->out);
            return true;
        }
        if (pat->kind == N_PAT_VARIANT) {
            if (!variant_arm(a, arm, st, tmp, tag, first, mark)) return false;
            first = false;
            continue;
        }
        if (pat->kind == N_PAT_IDENT && aot_is_enum(st)) {
            int64_t value = 0;
            if (!aot_enum_pattern(a, st, pat, &value)) return false;
            fputs(first ? "    if (" : "    else if (", a->out);
            fprintf(a->out, "%s == %lld) {\n", tag, (long long)value);
            if (!arm_body(a, arm->as.match_arm.body, mark, BLOW_NONE, st,
                          NULL)) {
                return false;
            }
            fputs("    }\n", a->out);
            first = false;
            continue;
        }
        if (pat->kind == N_PAT_IDENT) {
            fputs(first ? "    {\n" : "    else {\n", a->out);
            if (!arm_body(a, arm->as.match_arm.body, mark,
                          pat->as.pat_ident.name, st, tmp)) {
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
        if (!arm_body(a, arm->as.match_arm.body, mark, BLOW_NONE, st, NULL)) {
            return false;
        }
        fputs("    }\n", a->out);
        first = false;
    }
    return true;
}
