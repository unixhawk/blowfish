#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "aot.h"

bool aot_is_enum(AotType t) {
    return (int)t >= AOT_ENUM_BASE && (int)t < AOT_IFACE_BASE;
}

bool aot_is_iface(AotType t) {
    return (int)t >= AOT_IFACE_BASE && (int)t < AOT_FUNC_BASE;
}

AotType aot_enum_type(Aot *a, AotEnum *e) {
    return (AotType)(AOT_ENUM_BASE + (int)(e - a->enums));
}

AotEnum *aot_enum(Aot *a, AotType t) {
    int i = (int)t - AOT_ENUM_BASE;
    return (i >= 0 && (uint32_t)i < a->nenums) ? &a->enums[i] : NULL;
}

AotEnum *aot_find_enum(Aot *a, StrId name) {
    for (uint32_t i = 0; i < a->nenums; i++) {
        if (a->enums[i].name == name) return &a->enums[i];
    }
    return NULL;
}

static int64_t variant_value(Aot *a, AstNode *v, int64_t fallback) {
    if (!v->as.variant.has_value) return fallback;
    AstNode *n = &a->ast->nodes[v->as.variant.value];
    if (n->kind != N_INT) return fallback;
    uint32_t len = 0;
    const char *s = ast_str(a->ast, n->as.literal.text, &len);
    char tmp[64];
    if (len >= sizeof(tmp)) return fallback;
    memcpy(tmp, s, len);
    tmp[len] = '\0';
    return (int64_t)strtoll(tmp, NULL, 0);
}

bool aot_collect_enums(Aot *a, NodeId program) {
    AstNode *prog = &a->ast->nodes[program];
    for (uint32_t i = 0; i < prog->as.program.decls.count; i++) {
        NodeId id = a->ast->extra[prog->as.program.decls.start + i];
        AstNode *n = &a->ast->nodes[id];
        if (n->kind != N_ENUM) continue;
        if (a->nenums == 32 || n->as.enum_.variants.count > 16) {
            aot_error(a, n->span, "enum is too large for the AOT core");
            return false;
        }
        AotEnum *e = &a->enums[a->nenums];
        memset(e, 0, sizeof(*e));
        e->name = n->as.enum_.name;
        int64_t next = 0;
        for (uint32_t k = 0; k < n->as.enum_.variants.count; k++) {
            NodeId vid = a->ast->extra[n->as.enum_.variants.start + k];
            AstNode *v = &a->ast->nodes[vid];
            if (v->as.variant.has_payload) {
                if (v->as.variant.payload.count != 1) {
                    aot_error(a, v->span,
                              "AOT payload enums take exactly one value");
                    return false;
                }
                TypeId ptid = a->ast->extra[v->as.variant.payload.start];
                AotType pt = aot_type(a, ptid);
                if (pt != AOT_INT && pt != AOT_BOOL &&
                    pt != AOT_FLOAT && pt != AOT_STRING) {
                    aot_error(a, v->span,
                              "AOT enum payloads must be primitive or string");
                    return false;
                }
                e->payload = true;
                e->has_payload[e->nvars] = true;
                e->ptype[e->nvars] = pt;
            }
            e->vname[e->nvars] = v->as.variant.name;
            e->tag[e->nvars] = variant_value(a, v, next);
            next = e->tag[e->nvars] + 1;
            e->nvars++;
        }
        a->nenums++;
    }
    return true;
}

int aot_enum_variant(AotEnum *e, StrId name) {
    for (uint32_t i = 0; i < e->nvars; i++) {
        if (e->vname[i] == name) return (int)i;
    }
    return -1;
}

bool aot_is_payload_enum(Aot *a, AotType t) {
    AotEnum *e = aot_enum(a, t);
    return e && e->payload;
}

const char *aot_enum_payload_field(AotType pt) {
    if (pt == AOT_FLOAT) return "f";
    if (pt == AOT_STRING) return "s";
    return "i";
}

bool aot_enum_member(Aot *a, AstNode *member, AotType *type) {
    AstNode *obj = &a->ast->nodes[member->as.member.object];
    if (obj->kind != N_IDENT) return false;
    AotEnum *e = aot_find_enum(a, obj->as.ident.name);
    if (!e) return false;
    int vi = aot_enum_variant(e, member->as.member.name);
    if (vi < 0) {
        aot_error(a, member->span, "unknown enum variant");
        return false;
    }
    if (e->has_payload[vi]) {
        aot_error(a, member->span, "payload enum variant needs a value");
        return false;
    }
    if (e->payload) {
        fprintf(a->out, "((AotEnumVal){ .tag = %lld })",
                (long long)e->tag[vi]);
    } else {
        fprintf(a->out, "((int64_t)%lld)", (long long)e->tag[vi]);
    }
    *type = aot_enum_type(a, e);
    return true;
}

bool aot_enum_pattern(Aot *a, AotType t, AstNode *pat, int64_t *tag) {
    AotEnum *e = aot_enum(a, t);
    if (!e || pat->kind != N_PAT_IDENT) return false;
    int vi = aot_enum_variant(e, pat->as.pat_ident.name);
    if (vi < 0) {
        aot_error(a, pat->span, "unknown enum variant in match");
        return false;
    }
    if (e->has_payload[vi]) {
        aot_error(a, pat->span, "payload variant needs a pattern binding");
        return false;
    }
    *tag = e->tag[vi];
    return true;
}
