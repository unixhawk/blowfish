#include "token.h"
#include "verify_internal.h"

static bool device_expr(V *v, NodeId expr) {
    Ty t = infer_expr(v, expr);
    if (t.kind != TY_CLASS || !t.sym || t.sym->node == BLOW_NONE) return false;
    if (t.sym->node >= v->ast->node_count) return false;
    AstNode *c = &v->ast->nodes[t.sym->node];
    return c->kind == N_CLASS && c->as.class_.device;
}

void check_assign(V *v, AstNode *n) {
    check_expr(v, n->as.assign.target);
    check_expr(v, n->as.assign.value);

    AstNode *target = &v->ast->nodes[n->as.assign.target];
    if ((TokenKind)n->as.assign.op != TK_ASSIGN &&
        (target->kind == N_MEMBER || target->kind == N_INDEX)) {
        diag(v, "E0400", n->span,
             "compound assignment to a field or index is not supported by "
             "bytecode v0");
        return;
    }
    Sym *sym = target->kind == N_IDENT
                   ? scope_find(v->scope, target->as.ident.name)
                   : NULL;

    if (!sym && target->kind == N_MEMBER) {
        AstNode *obj = &v->ast->nodes[target->as.member.object];
        if (obj->kind == N_IDENT) {
            Sym *os = scope_find(v->scope, obj->as.ident.name);
            if (os && !os->is_mutable &&
                (os->kind == SYM_VAR || os->kind == SYM_CONST) &&
                !device_expr(v, target->as.member.object)) {
                char ob[64], fb[64];
                name_at(v->ast, obj->as.ident.name, ob, sizeof(ob));
                name_at(v->ast, target->as.member.name, fb, sizeof(fb));
                diag(v, "E0207", target->span,
                     "cannot assign to field `%s` of immutable binding `%s`",
                     fb, ob);
                return;
            }
        }
    }

    if (sym && !sym->is_mutable) {
        char nb[64];
        name_at(v->ast, target->as.ident.name, nb, sizeof(nb));
        diag(v, "E0207", target->span,
             "cannot assign to immutable binding `%s`", nb);
        return;
    }

    if (sym && sym->type != BLOW_NONE) {
        Ty want = ty_from_type(v, sym->type);
        Ty got = infer_expr(v, n->as.assign.value);
        if (!ty_assignable(v, want, got)) {
            char wb[64], gb[64];
            ty_display(v, want, wb, sizeof(wb));
            ty_display(v, got, gb, sizeof(gb));
            diag(v, "E0203", n->span,
                 "type mismatch in assignment: expected `%s`, got `%s`", wb,
                 gb);
        }
        return;
    }
    if (sym) {
        infer_store(v, sym, n->as.assign.value);
        return;
    }

    Ty want = infer_expr(v, n->as.assign.target);
    Ty got = infer_expr(v, n->as.assign.value);
    if (want.kind != TY_UNKNOWN && !ty_assignable(v, want, got)) {
        char wb[64], gb[64];
        ty_display(v, want, wb, sizeof(wb));
        ty_display(v, got, gb, sizeof(gb));
        diag(v, "E0203", n->span,
             "type mismatch in assignment: expected `%s`, got `%s`", wb, gb);
    }
}
