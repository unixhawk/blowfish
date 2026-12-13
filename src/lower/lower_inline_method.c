#include <string.h>

#include "lower_internal.h"

static NodeId find_method(L *l, NodeId cls, StrId name) {
    if (cls == BLOW_NONE || cls >= l->ast->node_count) {
        return BLOW_NONE;
    }
    AstNode *c = &l->ast->nodes[cls];
    if (c->kind != N_CLASS) {
        return BLOW_NONE;
    }
    for (uint32_t i = 0; i < c->as.class_.methods.count; i++) {
        NodeId mid = l->ast->extra[c->as.class_.methods.start + i];
        if (l->ast->nodes[mid].as.func.name == name) {
            return mid;
        }
    }
    return BLOW_NONE;
}

bool lower_inline_method_call(L *l, AstNode *n, AstNode *member) {
    if (l->cur_class == BLOW_NONE) {
        return false;
    }
    AstNode *obj = &l->ast->nodes[member->as.member.object];
    if (obj->kind != N_IDENT ||
        !lower_name_is(l, obj->as.ident.name, "self")) {
        return false;
    }
    NodeId mid = find_method(l, l->cur_class, member->as.member.name);
    if (mid == BLOW_NONE) {
        return false;
    }
    return lower_inline_ast(l, &l->ast->nodes[mid], n, (uint32_t)mid);
}
