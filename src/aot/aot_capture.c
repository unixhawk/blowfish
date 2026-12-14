#include <string.h>

#include "aot.h"
#include "aot_capture_int.h"

/*
 * Conservative free-name analysis for a lambda body. Pass one records every
 * name declared inside the lambda (params, locals, loop variables, catch
 * names and pattern bindings). Pass two records identifiers that are used but
 * not declared locally. Scoping is approximated: a name declared anywhere in
 * the lambda counts as local everywhere in it. Nested lambdas contribute
 * their free names transitively; names local to the enclosing lambda are not
 * added as free names.
 */

bool aot_cap_has(const StrId *v, uint32_t n, StrId x) {
    for (uint32_t i = 0; i < n; i++) {
        if (v[i] == x) return true;
    }
    return false;
}

void aot_cap_add(Cap *c, StrId *v, uint32_t *n, uint32_t max, StrId x) {
    if (x == BLOW_NONE || aot_cap_has(v, *n, x)) return;
    if (*n == max) {
        if (v == c->use) c->overflow = true;
        return;
    }
    v[(*n)++] = x;
}

bool aot_cap_collect(Ast *ast, AstNode *fn, Cap *c) {
    memset(c, 0, sizeof(*c));
    for (uint32_t i = 0; i < fn->as.func.params.count; i++) {
        NodeId pid = ast->extra[fn->as.func.params.start + i];
        aot_cap_add(c, c->decl, &c->nd, 64,
                    ast->nodes[pid].as.param.name);
    }
    if (fn->as.func.expr_body) {
        return aot_cap_walk_expr(c, ast, fn->as.func.body_expr);
    }
    if (!aot_cap_walk_stmt(c, ast, fn->as.func.body, true)) return false;
    return aot_cap_walk_stmt(c, ast, fn->as.func.body, false);
}

bool aot_capture_names(Aot *a, AstNode *fn, StrId *out, uint32_t *count) {
    Cap c;
    if (!aot_cap_collect(a->ast, fn, &c)) {
        aot_error(a, fn->span,
                  "unsupported declaration in a function value");
        return false;
    }
    if (c.overflow) {
        aot_error(a, fn->span, "too many captures for the AOT core");
        return false;
    }
    *count = c.nu;
    for (uint32_t i = 0; i < c.nu; i++) out[i] = c.use[i];
    return true;
}
