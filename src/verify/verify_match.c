#include <string.h>

#include "verify_internal.h"

void bind_pattern(V *v, NodeId pattern, Ty scrutinee) {
    if (pattern == BLOW_NONE || pattern >= v->ast->node_count) {
        return;
    }
    AstNode *n = &v->ast->nodes[pattern];
    if (n->kind == N_PAT_IDENT) {
        Sym *s = declare(v, n->as.pat_ident.name, SYM_CONST, -1, n->span);
        if (scrutinee.kind != TY_UNKNOWN) {
            s->has_inferred = true;
            s->inferred_kind = scrutinee.kind;
            s->inferred_name =
                scrutinee.sym ? scrutinee.sym->name : BLOW_NONE;
        }
    } else if (n->kind == N_PAT_VARIANT) {
        NodeId vid = scrutinee.kind == TY_ENUM
                         ? verify_find_variant(v, scrutinee.sym,
                                               n->as.pat_variant.name)
                         : BLOW_NONE;
        if (vid != BLOW_NONE) {
            AstNode *var = &v->ast->nodes[vid];
            if (n->as.pat_variant.args.count !=
                var->as.variant.payload.count) {
                diag(v, "E0204", n->span,
                     "variant pattern has %u value(s), variant has %u",
                     n->as.pat_variant.args.count,
                     var->as.variant.payload.count);
            }
        }
        for (uint32_t i = 0; i < n->as.pat_variant.args.count; i++) {
            NodeId sid =
                v->ast->extra[n->as.pat_variant.args.start + i];
            Ty sub = ty_unknown();
            if (vid != BLOW_NONE) {
                AstNode *var = &v->ast->nodes[vid];
                if (i < var->as.variant.payload.count) {
                    TypeId tid = (TypeId)v->ast
                                     ->extra[var->as.variant.payload.start + i];
                    sub = ty_from_type(v, tid);
                }
            }
            bind_pattern(v, sid, sub);
        }
    }
}

NodeId verify_find_variant(V *v, Sym *en, StrId name) {
    if (!en || en->node == BLOW_NONE || en->node >= v->ast->node_count) {
        return BLOW_NONE;
    }
    AstNode *n = &v->ast->nodes[en->node];
    if (n->kind != N_ENUM) {
        return BLOW_NONE;
    }
    for (uint32_t i = 0; i < n->as.enum_.variants.count; i++) {
        NodeId vid = v->ast->extra[n->as.enum_.variants.start + i];
        if (v->ast->nodes[vid].as.variant.name == name) {
            return vid;
        }
    }
    return BLOW_NONE;
}

void check_match(V *v, AstNode *n) {
    Ty t = infer_expr(v, n->as.match.scrutinee);
    if (t.kind != TY_ENUM || !t.sym || t.sym->node == BLOW_NONE) {
        return;
    }

    AstNode *en = &v->ast->nodes[t.sym->node];
    bool exhaustive = false;
    char missing[256];
    size_t mlen = 0;
    missing[0] = '\0';

    for (uint32_t vi = 0; vi < en->as.enum_.variants.count; vi++) {
        NodeId vid = v->ast->extra[en->as.enum_.variants.start + vi];
        StrId vname = v->ast->nodes[vid].as.variant.name;
        bool covered = false;

        for (uint32_t ai = 0; ai < n->as.match.arms.count && !covered; ai++) {
            NodeId aid = v->ast->extra[n->as.match.arms.start + ai];
            NodeId pat = v->ast->nodes[aid].as.match_arm.pattern;
            if (pat == BLOW_NONE || pat >= v->ast->node_count) {
                continue;
            }
            AstNode *p = &v->ast->nodes[pat];
            if (p->kind == N_PAT_WILD) {
                exhaustive = true;
                covered = true;
            } else if (p->kind == N_PAT_VARIANT &&
                       p->as.pat_variant.name == vname) {
                covered = true;
            } else if (p->kind == N_PAT_IDENT) {
                if (p->as.pat_ident.name == vname) {
                    covered = true;
                } else {
                    exhaustive = true; /* binding irrefutabil */
                }
            }
        }

        if (!covered && !exhaustive) {
            char nb[64];
            name_at(v->ast, vname, nb, sizeof(nb));
            if (mlen + strlen(nb) + 3 < sizeof(missing)) {
                if (mlen) {
                    missing[mlen++] = ',';
                    missing[mlen++] = ' ';
                }
                strcpy(missing + mlen, nb);
                mlen += strlen(nb);
            }
        }
    }

    if (!exhaustive && mlen) {
        diag(v, "E0206", n->span, "match is not exhaustive; missing: %s",
             missing);
    }
}
