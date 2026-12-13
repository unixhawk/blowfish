#include <stdlib.h>
#include <string.h>

#include "verify_internal.h"

static bool extern_declared(V *v, AstNode *prog, StrId name) {
    for (uint32_t i = 0; i < prog->as.program.decls.count; i++) {
        NodeId id = v->ast->extra[prog->as.program.decls.start + i];
        AstNode *n = &v->ast->nodes[id];
        if (n->kind == N_EXTERN && n->as.extern_.name == name) {
            return true;
        }
    }
    return false;
}

bool verify_program(Verifier *verifier, NodeId program) {
    V v;
    memset(&v, 0, sizeof(v));
    v.v = verifier;
    v.ast = verifier->ast;
    v.scope = NULL;
    v.current_class = BLOW_NONE;

    AstNode *prog = &v.ast->nodes[program];

    Scope global;
    scope_push(&v, &global);
    declare_builtins(&v);
    size_t host_count =
        verifier->host_names ? verifier->host_count : 0;
    for (size_t i = 0; i < host_count; i++) {
        const char *hn = verifier->host_names[i];
        StrId id = ast_str_add(v.ast, hn, (uint32_t)strlen(hn));
        if (extern_declared(&v, prog, id)) {
            continue;
        }
        declare(&v, id, SYM_FUNC, (int)verifier->host_arities[i],
                (BlowfishSpan){0});
    }

    for (uint32_t i = 0; i < prog->as.program.decls.count; i++) {
        declare_top(&v, v.ast->extra[prog->as.program.decls.start + i]);
    }

    infer_func_returns(&v, program);

    for (uint32_t i = 0; i < prog->as.program.decls.count; i++) {
        NodeId id = v.ast->extra[prog->as.program.decls.start + i];
        AstNode *n = &v.ast->nodes[id];
        if (n->kind == N_FUNC || n->kind == N_CLASS || n->kind == N_ENUM ||
            n->kind == N_INTERFACE || n->kind == N_EXTERN ||
            n->kind == N_VAL || n->kind == N_VAR || n->kind == N_CONST) {
            check_decl_body(&v, id);
        }
    }

    scope_pop(&v, &global);
    free(v.rets);
    free(v.mut_stack);
    return v.errors == 0;
}
