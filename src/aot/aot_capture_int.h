#ifndef BLOW_AOT_CAPTURE_INT_H
#define BLOW_AOT_CAPTURE_INT_H

#include "aot.h"

typedef struct {
    StrId decl[64];
    uint32_t nd;
    StrId use[AOT_CAP_USE];
    uint32_t nu;
    bool overflow;
} Cap;

bool aot_cap_has(const StrId *v, uint32_t n, StrId x);
void aot_cap_add(Cap *c, StrId *v, uint32_t *n, uint32_t max, StrId x);
bool aot_cap_collect(Ast *ast, AstNode *fn, Cap *c);
bool aot_cap_walk_expr(Cap *c, Ast *ast, NodeId id);
bool aot_cap_walk_stmt(Cap *c, Ast *ast, NodeId id, bool decl);
void aot_cap_decl_pat(Cap *c, Ast *ast, NodeId id);

#endif /* BLOW_AOT_CAPTURE_INT_H */
