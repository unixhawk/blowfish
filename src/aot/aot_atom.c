#include <stdio.h>
#include <string.h>

#include "aot.h"

static bool name_is(Aot *a, StrId id, const char *s) {
    uint32_t len = 0;
    const char *n = ast_str(a->ast, id, &len);
    size_t m = strlen(s);
    return len == m && memcmp(n, s, m) == 0;
}

static const char *order_name(Aot *a, NodeId id) {
    AstNode *n = &a->ast->nodes[id];
    if (n->kind != N_IDENT) return NULL;
    if (name_is(a, n->as.ident.name, "relaxed")) return "memory_order_relaxed";
    if (name_is(a, n->as.ident.name, "acquire")) return "memory_order_acquire";
    if (name_is(a, n->as.ident.name, "release")) return "memory_order_release";
    if (name_is(a, n->as.ident.name, "seqcst")) return "memory_order_seq_cst";
    return NULL;
}

bool aot_is_atom(AotType t) {
    return t == AOT_ATOM_INT || t == AOT_ATOM_FLOAT || t == AOT_ATOM_BOOL;
}

AotType aot_atom_of(AotType t) {
    if (t == AOT_INT) return AOT_ATOM_INT;
    if (t == AOT_FLOAT) return AOT_ATOM_FLOAT;
    if (t == AOT_BOOL) return AOT_ATOM_BOOL;
    return AOT_BAD;
}

AotType aot_atom_value(AotType t) {
    if (t == AOT_ATOM_INT) return AOT_INT;
    if (t == AOT_ATOM_FLOAT) return AOT_FLOAT;
    if (t == AOT_ATOM_BOOL) return AOT_BOOL;
    return AOT_BAD;
}

AotType aot_atom_type_of(Aot *a, AstNode *call) {
    AstNode *callee = &a->ast->nodes[call->as.call.callee];
    if (callee->kind != N_IDENT || !name_is(a, callee->as.ident.name, "atom")) {
        return AOT_BAD;
    }
    if (call->as.call.args.count != 1) return AOT_BAD;
    NodeId aid = a->ast->extra[call->as.call.args.start];
    NodeId eid = a->ast->nodes[aid].as.arg.value;
    bool ok = false;
    AotType at = aot_infer(a, eid, &ok);
    return ok ? aot_atom_of(at) : AOT_BAD;
}

bool aot_atom_call(Aot *a, AstNode *call, AotType *type, bool *handled) {
    *handled = false;
    AotType at = aot_atom_type_of(a, call);
    if (at == AOT_BAD) {
        AstNode *callee = &a->ast->nodes[call->as.call.callee];
        if (callee->kind == N_IDENT && name_is(a, callee->as.ident.name, "atom")) {
            aot_error(a, call->span, "AOT atom needs a primitive value");
            *handled = true;
            return false;
        }
        return true;
    }
    *handled = true;
    NodeId aid = a->ast->extra[call->as.call.args.start];
    NodeId eid = a->ast->nodes[aid].as.arg.value;
    const char *fn = at == AOT_ATOM_INT ? "aot_atom_i64"
                     : at == AOT_ATOM_FLOAT ? "aot_atom_f64" : "aot_atom_bool";
    fprintf(a->out, "%s(", fn);
    AotType vt;
    if (!aot_expr(a, eid, &vt)) return false;
    fputc(')', a->out);
    *type = at;
    return true;
}

AotType aot_atom_method_type(Aot *a, AstNode *call, AotType ot, bool *ok) {
    AstNode *callee = &a->ast->nodes[call->as.call.callee];
    if (name_is(a, callee->as.member.name, "load")) {
        return aot_atom_value(ot);
    }
    if (name_is(a, callee->as.member.name, "store")) return AOT_VOID;
    *ok = false;
    return AOT_BAD;
}

bool aot_atom_method_call(Aot *a, AstNode *call, AotType *type, bool *handled) {
    *handled = false;
    AstNode *callee = &a->ast->nodes[call->as.call.callee];
    if (callee->kind != N_MEMBER) return true;
    bool ok = true;
    AotType ot = aot_infer(a, callee->as.member.object, &ok);
    if (!ok || !aot_is_atom(ot)) return true;
    *handled = true;
    AstNode *obj = &a->ast->nodes[callee->as.member.object];
    if (obj->kind != N_IDENT) {
        aot_error(a, call->span, "AOT atom calls require a local receiver");
        return false;
    }
    AotSym *s = aot_find(a, obj->as.ident.name);
    if (!s) return false;
    AotType vt = aot_atom_value(ot);
    const char *kind = vt == AOT_INT ? "i64" : vt == AOT_FLOAT ? "f64" : "bool";
    if (name_is(a, callee->as.member.name, "load")) {
        if (call->as.call.args.count != 1) {
            aot_error(a, call->span, "atom.load takes one ordering");
            return false;
        }
        NodeId oid = a->ast->extra[call->as.call.args.start];
        const char *ord = order_name(a, a->ast->nodes[oid].as.arg.value);
        if (!ord) {
            aot_error(a, call->span, "unknown atom ordering");
            return false;
        }
        fprintf(a->out, "aot_atom_load_%s(%s, %s)", kind, s->cname, ord);
        *type = vt;
        return true;
    }
    if (name_is(a, callee->as.member.name, "store")) {
        if (call->as.call.args.count != 2) {
            aot_error(a, call->span, "atom.store takes a value and an ordering");
            return false;
        }
        NodeId vid = a->ast->extra[call->as.call.args.start];
        NodeId oid = a->ast->extra[call->as.call.args.start + 1];
        const char *ord = order_name(a, a->ast->nodes[oid].as.arg.value);
        if (!ord) {
            aot_error(a, call->span, "unknown atom ordering");
            return false;
        }
        fprintf(a->out, "aot_atom_store_%s(%s, ", kind, s->cname);
        AotType at;
        if (!aot_expr(a, a->ast->nodes[vid].as.arg.value, &at)) return false;
        fprintf(a->out, ", %s)", ord);
        *type = AOT_VOID;
        return true;
    }
    aot_error(a, call->span, "unknown atom method");
    return false;
}

void aot_emit_atom_support(Aot *a) {
    fputs("#include <stdatomic.h>\n"
          "typedef struct { _Atomic int64_t v; } AotAtomI64;\n"
          "typedef struct { _Atomic double v; } AotAtomF64;\n"
          "typedef struct { _Atomic bool v; } AotAtomBool;\n"
          "static AotAtomI64 *aot_atom_i64(int64_t v) {\n"
          "    AotAtomI64 *a = (AotAtomI64 *)aot_alloc(sizeof *a);\n"
          "    atomic_init(&a->v, v); return a;\n"
          "}\n"
          "static AotAtomF64 *aot_atom_f64(double v) {\n"
          "    AotAtomF64 *a = (AotAtomF64 *)aot_alloc(sizeof *a);\n"
          "    atomic_init(&a->v, v); return a;\n"
          "}\n"
          "static AotAtomBool *aot_atom_bool(bool v) {\n"
          "    AotAtomBool *a = (AotAtomBool *)aot_alloc(sizeof *a);\n"
          "    atomic_init(&a->v, v); return a;\n"
          "}\n"
          "static int64_t aot_atom_load_i64(AotAtomI64 *a, int mo) {\n"
          "    return atomic_load_explicit(&a->v, mo);\n"
          "}\n"
          "static double aot_atom_load_f64(AotAtomF64 *a, int mo) {\n"
          "    return atomic_load_explicit(&a->v, mo);\n"
          "}\n"
          "static bool aot_atom_load_bool(AotAtomBool *a, int mo) {\n"
          "    return atomic_load_explicit(&a->v, mo);\n"
          "}\n"
          "static void aot_atom_store_i64(AotAtomI64 *a, int64_t v, int mo) {\n"
          "    atomic_store_explicit(&a->v, v, mo);\n"
          "}\n"
          "static void aot_atom_store_f64(AotAtomF64 *a, double v, int mo) {\n"
          "    atomic_store_explicit(&a->v, v, mo);\n"
          "}\n"
          "static void aot_atom_store_bool(AotAtomBool *a, bool v, int mo) {\n"
          "    atomic_store_explicit(&a->v, v, mo);\n"
          "}\n\n", a->out);
}
