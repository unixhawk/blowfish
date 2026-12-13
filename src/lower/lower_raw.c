#include "lower_internal.h"

void compile_raw(L *l, AstNode *n) {
    l->raw_depth++;
    compile_block(l, n->as.raw_.body);
    l->raw_depth--;
}
