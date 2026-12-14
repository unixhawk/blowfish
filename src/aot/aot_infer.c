#include <string.h>

#include "aot.h"
#include "token.h"

static bool bin_bool(TokenKind k) {
    return k == TK_EQ_EQ || k == TK_BANG_EQ || k == TK_LT || k == TK_LE ||
           k == TK_GT || k == TK_GE || k == TK_AND_AND || k == TK_OR_OR;
}

AotType aot_infer(Aot *a, NodeId id, bool *ok) {
    AstNode *n = &a->ast->nodes[id];
    *ok = true;
    switch (n->kind) {
    case N_INT: return AOT_INT;
    case N_FLOAT: return AOT_FLOAT;
    case N_STRING: return AOT_STRING;
    case N_BOOL: return AOT_BOOL;
    case N_NIL: return AOT_NIL;
    case N_IDENT: {
        AotSym *s = aot_find(a, n->as.ident.name);
        if (s) return s->type;
        AotType ft = AOT_BAD;
        if (aot_func_type_of(a, n->as.ident.name, &ft)) return ft;
        *ok = false;
        return AOT_BAD;
    }
    case N_FUNC: {
        AotLambda *l = aot_find_lambda(a, id);
        if (!l) { *ok = false; return AOT_BAD; }
        return l->type;
    }
    case N_UNARY: {
        if ((TokenKind)n->as.unary.op == TK_KW_THREAD) {
            AotType t = aot_infer(a, n->as.unary.operand, ok);
            return *ok ? aot_thread_of(t) : AOT_BAD;
        }
        if ((TokenKind)n->as.unary.op == TK_KW_SPAWN) {
            AotType t = aot_infer(a, n->as.unary.operand, ok);
            return *ok ? aot_task_of(t) : AOT_BAD;
        }
        AotType t = aot_infer(a, n->as.unary.operand, ok);
        return (TokenKind)n->as.unary.op == TK_BANG ? AOT_BOOL : t;
    }
    case N_LIST: {
        if (n->as.list.items.count == 0) { *ok = false; return AOT_BAD; }
        bool lok = true;
        AotType et = aot_infer(a, a->ast->extra[n->as.list.items.start], &lok);
        for (uint32_t i = 1; i < n->as.list.items.count; i++) {
            NodeId xid = a->ast->extra[n->as.list.items.start + i];
            if (aot_infer(a, xid, &lok) != et) { *ok = false; return AOT_BAD; }
        }
        return lok ? aot_list_of(et) : AOT_BAD;
    }
    case N_MAP: {
        AotType mt;
        if (!aot_map_literal_type(a, n, &mt)) { *ok = false; return AOT_BAD; }
        return mt;
    }
    case N_INDEX: {
        AotType ot = aot_infer(a, n->as.index.object, ok);
        if (!*ok) { *ok = false; return AOT_BAD; }
        if (ot == AOT_SELECT) {
            AotType et = aot_select_index_type(a, n->as.index.index);
            if (et == AOT_BAD) { *ok = false; return AOT_BAD; }
            return et;
        }
        if (aot_is_map(ot)) return aot_map_value(ot);
        if (!aot_is_list(ot)) { *ok = false; return AOT_BAD; }
        return aot_list_elem(ot);
    }
    case N_BINARY: {
        TokenKind op = (TokenKind)n->as.binary.op;
        AotType l = aot_infer(a, n->as.binary.lhs, ok);
        AotType r = aot_infer(a, n->as.binary.rhs, ok);
        if (op == TK_PLUS && (l == AOT_STRING || r == AOT_STRING)) {
            return AOT_STRING;
        }
        if (bin_bool(op)) return AOT_BOOL;
        return (l == AOT_FLOAT || r == AOT_FLOAT) ? AOT_FLOAT : AOT_INT;
    }
    case N_MEMBER: {
        AstNode *obj = &a->ast->nodes[n->as.member.object];
        if (obj->kind == N_IDENT) {
            AotEnum *en = aot_find_enum(a, obj->as.ident.name);
            if (en) return aot_enum_type(a, en);
        }
        AotType ot = aot_infer(a, n->as.member.object, ok);
        if (!*ok || !aot_is_class(ot)) { *ok = false; return AOT_BAD; }
        AotClass *cl = aot_class(a, ot);
        int fi = aot_find_field(cl, n->as.member.name);
        if (fi < 0) { *ok = false; return AOT_BAD; }
        return cl->ftype[fi];
    }
    case N_CALL: {
        AstNode *c = &a->ast->nodes[n->as.call.callee];
        if (c->kind == N_IDENT) {
            AotSym *s = aot_find(a, c->as.ident.name);
            if (s && aot_is_func(s->type)) return aot_func_ret(a, s->type);
        }
        if (c->kind == N_FUNC) {
            AotLambda *l = aot_find_lambda(a, n->as.call.callee);
            if (!l) { *ok = false; return AOT_BAD; }
            return aot_func_ret(a, l->type);
        }
        AotType atom = aot_atom_type_of(a, n);
        if (atom != AOT_BAD) return atom;
        AotType chan = aot_channel_type_of(a, n);
        if (chan != AOT_BAD) return chan;
        AotType sh = aot_shared_type_of(a, n);
        if (sh != AOT_BAD) return sh;
        if (c->kind == N_MEMBER) {
            AotType et = aot_enum_call_type(a, n);
            if (et != AOT_BAD) return et;
            AotType at = aot_atom_type_of(a, n);
            if (at != AOT_BAD) return at;
            AotType ot = aot_infer(a, c->as.member.object, ok);
            if (*ok && aot_is_atom(ot)) {
                return aot_atom_method_type(a, n, ot, ok);
            }
            if (*ok && aot_is_task(ot)) {
                return aot_task_method_type(a, n, ot, ok);
            }
            if (*ok && aot_is_thread(ot)) {
                return aot_thread_method_type(a, n, ot, ok);
            }
            if (*ok && aot_is_chan(ot)) {
                return aot_channel_method_type(a, n, ot, ok);
            }
            if (*ok && aot_is_shared(ot)) {
                return aot_shared_method_type(a, n, ot, ok);
            }
            if (*ok && aot_is_map(ot)) {
                return aot_map_method_type(a, n, ot, ok);
            }
            if (*ok && aot_is_iface(ot)) {
                AotIface *in = aot_iface(a, ot);
                for (uint32_t i = 0; i < in->nmethods; i++) {
                    if (in->mname[i] == c->as.member.name) return in->mret[i];
                }
                *ok = false;
                return AOT_BAD;
            }
        }
        if (c->kind == N_MEMBER) {
            AotType ot = aot_infer(a, c->as.member.object, ok);
            if (!*ok || !aot_is_class(ot)) { *ok = false; return AOT_BAD; }
            AotMethod *m = aot_find_method(a, aot_class(a, ot),
                                           c->as.member.name);
            if (!m) { *ok = false; return AOT_BAD; }
            return m->ret;
        }
        if (c->kind != N_IDENT) { *ok = false; return AOT_BAD; }
        if (aot_select_name(a, c->as.ident.name)) return AOT_SELECT;
        AotClass *cl = aot_find_class(a, c->as.ident.name);
        if (cl) return (AotType)(AOT_CLASS_BASE + (int)(cl - a->classes));
        uint32_t ln = 0;
        bool eh = false;
        AotType et = aot_extern_type(a, n, &eh);
        if (eh) return et;
        const char *nm = ast_str(a->ast, c->as.ident.name, &ln);
        if (ln == 3 && memcmp(nm, "len", 3) == 0) return AOT_INT;
        if (ln == 3 && memcmp(nm, "str", 3) == 0) return AOT_STRING;
        int fi = aot_find_func(a, c->as.ident.name);
        if (fi < 0) { *ok = false; return AOT_BAD; }
        return a->fret[fi];
    }
    case N_CAST:
        return aot_type(a, n->as.cast.type);
    default:
        *ok = false;
        return AOT_BAD;
    }
}
