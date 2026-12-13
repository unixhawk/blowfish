#include <string.h>

#include "verify_internal.h"

bool class_implements(V *v, Sym *cls, Sym *iface) {
    if (!cls || !iface || cls->node == BLOW_NONE ||
        iface->node == BLOW_NONE || cls->node >= v->ast->node_count ||
        iface->node >= v->ast->node_count) {
        return false;
    }
    AstNode *c = &v->ast->nodes[cls->node];
    AstNode *i = &v->ast->nodes[iface->node];
    if (c->kind != N_CLASS || i->kind != N_INTERFACE) {
        return false;
    }

    bool declared = false;
    for (uint32_t k = 0; k < c->as.class_.interfaces.count; k++) {
        if (v->ast->extra[c->as.class_.interfaces.start + k] ==
            i->as.interface_.name) {
            declared = true;
            break;
        }
    }
    if (!declared) {
        return false;
    }

    for (uint32_t k = 0; k < i->as.interface_.methods.count; k++) {
        NodeId sid = v->ast->extra[i->as.interface_.methods.start + k];
        AstNode *sig = &v->ast->nodes[sid];
        NodeId mid =
            verify_find_class_method(v, c, sig->as.method_sig.name);
        if (mid == BLOW_NONE) {
            return false;
        }
        AstNode *m = &v->ast->nodes[mid];
        if (m->as.func.params.count != sig->as.method_sig.params.count) {
            return false;
        }
        if (sig->as.method_sig.has_ret) {
            if (!m->as.func.has_ret) {
                return false;
            }
            Ty want = ty_from_type(v, sig->as.method_sig.ret);
            Ty got = ty_from_type(v, m->as.func.ret);
            if (!ty_assignable(v, want, got)) {
                return false;
            }
        }
    }
    return true;
}

void check_class_interfaces(V *v, AstNode *cls) {
    char cb[64];
    name_at(v->ast, cls->as.class_.name, cb, sizeof(cb));

    for (uint32_t i = 0; i < cls->as.class_.interfaces.count; i++) {
        StrId iname = v->ast->extra[cls->as.class_.interfaces.start + i];
        Sym *sym = scope_find(v->scope, iname);
        if (!sym || sym->kind != SYM_INTERFACE) {
            char ib[64];
            name_at(v->ast, iname, ib, sizeof(ib));
            diag(v, "E0215", cls->span, "`%s` is not an interface", ib);
            continue;
        }
        AstNode *iface = &v->ast->nodes[sym->node];
        char ib[64];
        name_at(v->ast, sym->name, ib, sizeof(ib));

        for (uint32_t k = 0; k < iface->as.interface_.methods.count; k++) {
            NodeId sid =
                v->ast->extra[iface->as.interface_.methods.start + k];
            AstNode *sig = &v->ast->nodes[sid];
            char mb[64];
            name_at(v->ast, sig->as.method_sig.name, mb, sizeof(mb));

            NodeId mid = verify_find_class_method(
                v, cls, sig->as.method_sig.name);
            if (mid == BLOW_NONE) {
                diag(v, "E0214", cls->span,
                     "class `%s` does not implement method `%s` from `%s`",
                     cb, mb, ib);
                continue;
            }
            AstNode *m = &v->ast->nodes[mid];
            if (m->as.func.params.count !=
                sig->as.method_sig.params.count) {
                diag(v, "E0204", m->span,
                     "method `%s`: `%s` expects %u parameter(s), class has %u",
                     mb, ib, sig->as.method_sig.params.count,
                     m->as.func.params.count);
                continue;
            }
            if (sig->as.method_sig.has_ret) {
                Ty want = ty_from_type(v, sig->as.method_sig.ret);
                Ty got = m->as.func.has_ret
                             ? ty_from_type(v, m->as.func.ret)
                             : ty_unknown();
                if (!m->as.func.has_ret ||
                    !ty_assignable(v, want, got)) {
                    diag(v, "E0203", m->span,
                         "method `%s`: signature does not match `%s`", mb,
                         ib);
                }
            }
        }
    }
}

void check_method_args(V *v, Sym *owner, AstNode *member, AstNode *call) {
    if (!owner || owner->node == BLOW_NONE ||
        owner->node >= v->ast->node_count) {
        return;
    }
    AstNode *o = &v->ast->nodes[owner->node];
    NodeId def = BLOW_NONE;
    if (o->kind == N_CLASS) {
        def = verify_find_class_method(v, o, member->as.member.name);
    } else if (o->kind == N_INTERFACE) {
        def = verify_find_iface_method(v, o, member->as.member.name);
    }
    if (def == BLOW_NONE || def >= v->ast->node_count) {
        return;
    }
    AstNode *m = &v->ast->nodes[def];
    IdRange params;
    if (m->kind == N_FUNC) {
        params = m->as.func.params;
    } else if (m->kind == N_METHOD_SIG) {
        params = m->as.method_sig.params;
    } else {
        return;
    }
    uint32_t given = call->as.call.args.count;
    char nb[64];
    name_at(v->ast, member->as.member.name, nb, sizeof(nb));
    if (given != params.count) {
        diag(v, "E0204", member->span,
             "method `%s` expects %u argument(s), got %u", nb, params.count,
             given);
        return;
    }
    for (uint32_t i = 0; i < given; i++) {
        NodeId pid = v->ast->extra[params.start + i];
        NodeId aid = v->ast->extra[call->as.call.args.start + i];
        AstNode *arg = &v->ast->nodes[aid];
        Ty want = ty_from_type(v, v->ast->nodes[pid].as.param.type);
        Ty got = infer_expr(v, arg->as.arg.value);
        if (!ty_assignable(v, want, got)) {
            char wb[64], gb[64];
            ty_display(v, want, wb, sizeof(wb));
            ty_display(v, got, gb, sizeof(gb));
            diag(v, "E0203", arg->span,
                 "argument %u: expected `%s`, got `%s`", i + 1, wb, gb);
        }
    }
}
