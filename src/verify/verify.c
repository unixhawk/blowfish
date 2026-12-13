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

static bool is_declaration(NodeKind kind) {
    return kind == N_FUNC || kind == N_CLASS || kind == N_ENUM ||
           kind == N_INTERFACE || kind == N_EXTERN || kind == N_VAL ||
           kind == N_VAR || kind == N_CONST;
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
        if (is_declaration(n->kind)) {
            check_decl_body(&v, id);
        } else {
            check_stmt(&v, id);
        }
    }

    scope_pop(&v, &global);
    free(v.rets);
    free(v.mut_stack);
    return v.errors == 0;
}
