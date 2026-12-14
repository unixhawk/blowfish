#include <stdio.h>
#include <string.h>

#include "aot.h"
#include "token.h"

/*
 * AOT maps are restricted to string keys and one homogeneous value type per
 * map: int, float, bool or string. Keys must be compile-time string literals
 * (identifier keys are string literals by construction). The map type is
 * inferred from the literal, so a bare `map` annotation is not usable on its
 * own. Class fields, parameters and return values of map type stay outside
 * this slice, and `for k, v in map` is not implemented yet.
 */
bool aot_is_map(AotType t) {
    return (int)t >= AOT_MAP_INT && (int)t <= AOT_MAP_STRING;
}

AotType aot_map_of_value(AotType v) {
    switch (v) {
    case AOT_INT: return AOT_MAP_INT;
    case AOT_FLOAT: return AOT_MAP_FLOAT;
    case AOT_BOOL: return AOT_MAP_BOOL;
    case AOT_STRING: return AOT_MAP_STRING;
    default: return AOT_BAD;
    }
}

AotType aot_map_value(AotType t) {
    switch (t) {
    case AOT_MAP_INT: return AOT_INT;
    case AOT_MAP_FLOAT: return AOT_FLOAT;
    case AOT_MAP_BOOL: return AOT_BOOL;
    case AOT_MAP_STRING: return AOT_STRING;
    default: return AOT_BAD;
    }
}

bool aot_map_literal_type(Aot *a, AstNode *n, AotType *vt) {
    uint32_t count = n->as.map.entries.count;
    if (count == 0) return false;
    NodeId eid = a->ast->extra[n->as.map.entries.start];
    AstNode *e = &a->ast->nodes[eid];
    bool ok = true;
    AotType t = aot_infer(a, e->as.map_entry.value, &ok);
    if (!ok || aot_map_of_value(t) == AOT_BAD) return false;
    for (uint32_t i = 1; i < count; i++) {
        eid = a->ast->extra[n->as.map.entries.start + i];
        e = &a->ast->nodes[eid];
        if (aot_infer(a, e->as.map_entry.value, &ok) != t || !ok) return false;
    }
    *vt = t;
    return true;
}

bool aot_map_literal(Aot *a, AstNode *n, AotType *type) {
    AotType vt;
    if (!aot_map_literal_type(a, n, &vt)) {
        aot_error(a, n->span,
                  "AOT maps need at least one entry with primitive or string values");
        return false;
    }
    uint32_t count = n->as.map.entries.count;
    fputs("aot_map_lit((const char *[]){", a->out);
    for (uint32_t i = 0; i < count; i++) {
        NodeId eid = a->ast->extra[n->as.map.entries.start + i];
        AstNode *e = &a->ast->nodes[eid];
        AstNode *k = &a->ast->nodes[e->as.map_entry.key];
        if (k->kind != N_STRING) {
            aot_error(a, k->span, "AOT map keys must be string literals");
            return false;
        }
        if (i) fputs(", ", a->out);
        aot_emit_string(a, k->as.literal.text);
    }
    fprintf(a->out, "}, (%s[]){", aot_ctype(a, vt));
    for (uint32_t i = 0; i < count; i++) {
        NodeId eid = a->ast->extra[n->as.map.entries.start + i];
        AstNode *e = &a->ast->nodes[eid];
        AotType t;
        if (i) fputs(", ", a->out);
        if (!aot_expr(a, e->as.map_entry.value, &t)) return false;
        if (t != vt) {
            aot_error(a, a->ast->nodes[e->as.map_entry.value].span,
                      "AOT map values must all have one type");
            return false;
        }
    }
    fprintf(a->out, "}, %u, sizeof(%s))", count, aot_ctype(a, vt));
    *type = aot_map_of_value(vt);
    return true;
}

bool aot_map_index_expr(Aot *a, AstNode *n, AotType ot, AotType *type) {
    AstNode *obj = &a->ast->nodes[n->as.index.object];
    if (obj->kind != N_IDENT) {
        aot_error(a, n->span, "AOT map indexing requires a local map");
        return false;
    }
    AotSym *s = aot_find(a, obj->as.ident.name);
    if (!s || !aot_is_map(s->type)) {
        aot_error(a, n->span, "AOT map indexing requires a local map");
        return false;
    }
    AotType vt = aot_map_value(ot);
    if (vt == AOT_BAD) {
        aot_error(a, n->span, "unsupported AOT map value type");
        return false;
    }
    bool ok = true;
    AotType kt = aot_infer(a, n->as.index.index, &ok);
    if (!ok || kt != AOT_STRING) {
        aot_error(a, n->span, "AOT map keys must be strings");
        return false;
    }
    fprintf(a->out, "(*(%s *)aot_map_ref(&%s, ", aot_ctype(a, vt), s->cname);
    AotType t;
    if (!aot_expr(a, n->as.index.index, &t)) return false;
    fputs("))", a->out);
    *type = vt;
    return true;
}

bool aot_map_index_assign(Aot *a, AstNode *assign, AotSym *s) {
    if (assign->as.assign.op != TK_ASSIGN) {
        aot_error(a, assign->span,
                  "AOT map index assignment supports only `=`");
        return false;
    }
    AstNode *target = &a->ast->nodes[assign->as.assign.target];
    bool ok = true;
    AotType kt = aot_infer(a, target->as.index.index, &ok);
    if (!ok || kt != AOT_STRING) {
        aot_error(a, target->span, "AOT map keys must be strings");
        return false;
    }
    AotType vt = aot_map_value(s->type);
    if (vt == AOT_BAD) {
        aot_error(a, target->span, "unsupported AOT map value type");
        return false;
    }
    fputs("    { const char *mk = ", a->out);
    AotType t;
    if (!aot_expr(a, target->as.index.index, &t)) return false;
    fprintf(a->out, "; %s mv = ", aot_ctype(a, vt));
    if (!aot_expr(a, assign->as.assign.value, &t)) return false;
    if (t != vt) {
        aot_error(a, a->ast->nodes[assign->as.assign.value].span,
                  "AOT map value type does not match the map");
        return false;
    }
    fprintf(a->out, "; aot_map_set(&%s, mk, &mv); }\n", s->cname);
    return true;
}
