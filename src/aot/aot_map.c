#include <stdio.h>
#include <string.h>

#include "aot.h"
#include "token.h"

/*
 * AOT maps use AotKey values (int, bool or string) and one homogeneous value
 * type. AotMap is a pointer handle, so assignment aliases like VM maps.
 */
bool aot_is_map(AotType t) {
    return (int)t >= AOT_MAP_INT && (int)t <= AOT_BMAP_STRING;
}

AotType aot_map_of(AotType key, AotType val) {
    if (key != AOT_STRING && key != AOT_INT && key != AOT_BOOL) return AOT_BAD;
    int base = key == AOT_STRING ? 0 : key == AOT_INT ? 4 : 8;
    int v = val == AOT_INT ? 0 : val == AOT_FLOAT ? 1 :
            val == AOT_BOOL ? 2 : val == AOT_STRING ? 3 : -1;
    if (v < 0) return AOT_BAD;
    return (AotType)((int)AOT_MAP_INT + base + v);
}

AotType aot_map_of_value(AotType v) { return aot_map_of(AOT_STRING, v); }

AotType aot_map_value(AotType t) {
    int i = ((int)t - (int)AOT_MAP_INT) % 4;
    return i == 0 ? AOT_INT : i == 1 ? AOT_FLOAT : i == 2 ? AOT_BOOL : AOT_STRING;
}

AotType aot_map_key_elem(AotType t) {
    int i = ((int)t - (int)AOT_MAP_INT) / 4;
    return i == 0 ? AOT_STRING : i == 1 ? AOT_INT : AOT_BOOL;
}

static AotType key_type(Aot *a, AstNode *k) {
    if (k->kind == N_STRING) return AOT_STRING;
    if (k->kind == N_INT) return AOT_INT;
    if (k->kind == N_BOOL) return AOT_BOOL;
    (void)a;
    return AOT_BAD;
}

static const char *key_fn(AotType kt) {
    return kt == AOT_INT ? "aot_key_i64" :
           kt == AOT_BOOL ? "aot_key_bool" : "aot_key_str";
}

static bool emit_key(Aot *a, NodeId id, AotType kt) {
    AstNode *n = &a->ast->nodes[id];
    if (kt == AOT_STRING && n->kind == N_STRING) {
        fputs("aot_key_str(", a->out);
        AotType t;
        if (!aot_expr(a, id, &t)) return false;
    } else {
        fprintf(a->out, "%s(", key_fn(kt));
        AotType t;
        if (!aot_expr(a, id, &t)) return false;
    }
    fputc(')', a->out);
    return true;
}

bool aot_map_obj_expr(Aot *a, NodeId id, AotType *type) {
    bool ok = true;
    AotType t = aot_infer(a, id, &ok);
    if (!ok || !aot_is_map(t)) {
        aot_error(a, a->ast->nodes[id].span,
                  "AOT map operation requires a map value");
        return false;
    }
    if (!aot_expr(a, id, &t)) return false;
    *type = t;
    return true;
}

bool aot_map_literal_type(Aot *a, AstNode *n, AotType *map_type) {
    uint32_t count = n->as.map.entries.count;
    if (count == 0) return false;
    NodeId eid = a->ast->extra[n->as.map.entries.start];
    AstNode *e = &a->ast->nodes[eid];
    AotType kt = key_type(a, &a->ast->nodes[e->as.map_entry.key]);
    bool ok = true;
    AotType vt = aot_infer(a, e->as.map_entry.value, &ok);
    if (!ok || kt == AOT_BAD || aot_map_of(kt, vt) == AOT_BAD) return false;
    for (uint32_t i = 1; i < count; i++) {
        eid = a->ast->extra[n->as.map.entries.start + i];
        e = &a->ast->nodes[eid];
        if (key_type(a, &a->ast->nodes[e->as.map_entry.key]) != kt) return false;
        if (aot_infer(a, e->as.map_entry.value, &ok) != vt || !ok) return false;
    }
    *map_type = aot_map_of(kt, vt);
    return true;
}

bool aot_map_literal(Aot *a, AstNode *n, AotType *type) {
    AotType mt;
    if (!aot_map_literal_type(a, n, &mt)) {
        aot_error(a, n->span,
                  "AOT maps need one key type and one primitive/string value type");
        return false;
    }
    AotType kt = aot_map_key_elem(mt), vt = aot_map_value(mt);
    uint32_t count = n->as.map.entries.count;
    fputs("aot_map_lit((AotKey[]){", a->out);
    for (uint32_t i = 0; i < count; i++) {
        NodeId eid = a->ast->extra[n->as.map.entries.start + i];
        AstNode *e = &a->ast->nodes[eid];
        if (i) fputs(", ", a->out);
        if (!emit_key(a, e->as.map_entry.key, kt)) return false;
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
    *type = mt;
    return true;
}

bool aot_map_index_expr(Aot *a, AstNode *n, AotType ot, AotType *type) {
    AotType vt = aot_map_value(ot), kt = aot_map_key_elem(ot);
    bool ok = true;
    AotType lit = aot_infer(a, n->as.index.index, &ok);
    if (!ok || lit != kt) {
        aot_error(a, n->span, "AOT map key type mismatch");
        return false;
    }
    fprintf(a->out, "(*(%s *)aot_map_ref(", aot_ctype(a, vt));
    AotType mot;
    if (!aot_map_obj_expr(a, n->as.index.object, &mot)) return false;
    fputs(", ", a->out);
    if (!emit_key(a, n->as.index.index, kt)) return false;
    fputs("))", a->out);
    *type = vt;
    return true;
}

bool aot_map_index_assign(Aot *a, AstNode *assign, AotType mtype,
                          NodeId objid) {
    if (assign->as.assign.op != TK_ASSIGN) {
        aot_error(a, assign->span,
                  "AOT map index assignment supports only `=`");
        return false;
    }
    AstNode *target = &a->ast->nodes[assign->as.assign.target];
    AotType kt = aot_map_key_elem(mtype);
    bool ok = true;
    if (aot_infer(a, target->as.index.index, &ok) != kt || !ok) {
        aot_error(a, target->span, "AOT map key type mismatch");
        return false;
    }
    AotType vt = aot_map_value(mtype);
    fputs("    { AotKey mk = ", a->out);
    if (!emit_key(a, target->as.index.index, kt)) return false;
    fprintf(a->out, "; %s mv = ", aot_ctype(a, vt));
    AotType t;
    if (!aot_expr(a, assign->as.assign.value, &t)) return false;
    if (t != vt) {
        aot_error(a, a->ast->nodes[assign->as.assign.value].span,
                  "AOT map value type does not match the map");
        return false;
    }
    fputs("; aot_map_set(", a->out);
    AotType mot;
    if (!aot_map_obj_expr(a, objid, &mot)) return false;
    fputs(", mk, &mv); }\n", a->out);
    return true;
}
