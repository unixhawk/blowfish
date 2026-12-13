#include <stdlib.h>
#include <string.h>

#include "verify_internal.h"

void ret_infer_set(V *v, NodeId node, Ty t) {
    for (size_t i = 0; i < v->rcount; i++) {
        if (v->rets[i].node == node) {
            v->rets[i].kind = t.kind;
            v->rets[i].name = t.sym ? t.sym->name : BLOW_NONE;
            return;
        }
    }
    if (v->rcount == v->rcap) {
        size_t cap = v->rcap ? v->rcap * 2 : 8;
        RetInfer *p =
            (RetInfer *)realloc(v->rets, cap * sizeof(RetInfer));
        if (!p) {
            return;
        }
        v->rets = p;
        v->rcap = cap;
    }
    RetInfer *r = &v->rets[v->rcount++];
    r->node = node;
    r->kind = t.kind;
    r->name = t.sym ? t.sym->name : BLOW_NONE;
}

bool ret_infer_get(V *v, NodeId node, Ty *out) {
    for (size_t i = 0; i < v->rcount; i++) {
        if (v->rets[i].node != node) {
            continue;
        }
        out->kind = v->rets[i].kind;
        out->sym = NULL;
        if ((out->kind == TY_CLASS || out->kind == TY_ENUM ||
             out->kind == TY_INTERFACE) &&
            v->rets[i].name != BLOW_NONE) {
            out->sym = scope_find(v->scope, v->rets[i].name);
        }
        return true;
    }
    return false;
}

NodeId verify_find_class_method(V *v, AstNode *cls, StrId name) {
    for (uint32_t i = 0; i < cls->as.class_.methods.count; i++) {
        NodeId mid = v->ast->extra[cls->as.class_.methods.start + i];
        if (v->ast->nodes[mid].as.func.name == name) {
            return mid;
        }
    }
    return BLOW_NONE;
}

NodeId verify_find_iface_method(V *v, AstNode *iface, StrId name) {
    for (uint32_t i = 0; i < iface->as.interface_.methods.count; i++) {
        NodeId sid =
            v->ast->extra[iface->as.interface_.methods.start + i];
        if (v->ast->nodes[sid].as.method_sig.name == name) {
            return sid;
        }
    }
    return BLOW_NONE;
}

static NodeId find_field(V *v, AstNode *cls, StrId name) {
    for (uint32_t i = 0; i < cls->as.class_.fields.count; i++) {
        NodeId fid = v->ast->extra[cls->as.class_.fields.start + i];
        if (v->ast->nodes[fid].as.field.name == name) {
            return fid;
        }
    }
    return BLOW_NONE;
}

bool class_has_field(V *v, Sym *cls, StrId name) {
    if (!cls || cls->node == BLOW_NONE || cls->node >= v->ast->node_count) {
        return false;
    }
    AstNode *c = &v->ast->nodes[cls->node];
    return c->kind == N_CLASS && find_field(v, c, name) != BLOW_NONE;
}

Ty class_field_type(V *v, Sym *cls, StrId name) {
    Ty u = ty_unknown();
    if (!cls || cls->node == BLOW_NONE || cls->node >= v->ast->node_count) {
        return u;
    }
    AstNode *c = &v->ast->nodes[cls->node];
    if (c->kind != N_CLASS) {
        return u;
    }
    NodeId fid = find_field(v, c, name);
    if (fid == BLOW_NONE) {
        return u;
    }
    return ty_from_type(v, v->ast->nodes[fid].as.field.type);
}

bool owner_has_method(V *v, Sym *owner, StrId name) {
    if (!owner || owner->node == BLOW_NONE ||
        owner->node >= v->ast->node_count) {
        return false;
    }
    AstNode *o = &v->ast->nodes[owner->node];
    if (o->kind == N_CLASS) {
        return verify_find_class_method(v, o, name) != BLOW_NONE;
    }
    if (o->kind == N_INTERFACE) {
        return verify_find_iface_method(v, o, name) != BLOW_NONE;
    }
    return false;
}

Ty owner_method_ret(V *v, Sym *owner, StrId name) {
    Ty u = ty_unknown();
    if (!owner || owner->node == BLOW_NONE ||
        owner->node >= v->ast->node_count) {
        return u;
    }
    AstNode *o = &v->ast->nodes[owner->node];
    if (o->kind == N_CLASS) {
        NodeId mid = verify_find_class_method(v, o, name);
        if (mid == BLOW_NONE) {
            return u;
        }
        AstNode *m = &v->ast->nodes[mid];
        if (m->as.func.has_ret) {
            return ty_from_type(v, m->as.func.ret);
        }
        Ty inferred;
        return ret_infer_get(v, mid, &inferred) ? inferred : u;
    }
    if (o->kind == N_INTERFACE) {
        NodeId sid = verify_find_iface_method(v, o, name);
        if (sid == BLOW_NONE) {
            return u;
        }
        AstNode *s = &v->ast->nodes[sid];
        return s->as.method_sig.has_ret
                   ? ty_from_type(v, s->as.method_sig.ret)
                   : u;
    }
    return u;
}

void check_member_field(V *v, AstNode *member) {
    Ty t = infer_expr(v, member->as.member.object);
    if (t.kind != TY_CLASS || !t.sym) {
        return;
    }
    if (class_has_field(v, t.sym, member->as.member.name)) {
        return;
    }
    char cb[64], nb[64];
    name_at(v->ast, t.sym->name, cb, sizeof(cb));
    name_at(v->ast, member->as.member.name, nb, sizeof(nb));
    diag(v, "E0208", member->span, "class `%s` has no field `%s`", cb, nb);
}

void check_member_call(V *v, AstNode *call, AstNode *member) {
    Ty t = infer_expr(v, member->as.member.object);
    if ((t.kind != TY_CLASS && t.kind != TY_INTERFACE) || !t.sym) {
        return;
    }
    if (owner_has_method(v, t.sym, member->as.member.name)) {
        check_method_args(v, t.sym, member, call);
        AstNode *obj = &v->ast->nodes[member->as.member.object];
        if (t.kind == TY_CLASS && obj->kind == N_IDENT) {
            Sym *os = scope_find(v->scope, obj->as.ident.name);
            if (os && !os->is_mutable &&
                (os->kind == SYM_VAR || os->kind == SYM_CONST) &&
                class_method_mutates(v, t.sym, member->as.member.name)) {
                char ob[64], mb[64];
                name_at(v->ast, obj->as.ident.name, ob, sizeof(ob));
                name_at(v->ast, member->as.member.name, mb, sizeof(mb));
                diag(v, "E0207", member->span,
                     "cannot call mutating method `%s` on immutable binding "
                     "`%s`",
                     mb, ob);
            }
        }
        return;
    }
    char cb[64], nb[64];
    name_at(v->ast, t.sym->name, cb, sizeof(cb));
    name_at(v->ast, member->as.member.name, nb, sizeof(nb));
    diag(v, "E0218", member->span, "%s `%s` has no method `%s`",
         t.kind == TY_CLASS ? "class" : "interface", cb, nb);
}
