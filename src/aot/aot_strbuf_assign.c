#include <stdio.h>

#include "aot.h"
#include "token.h"

bool aot_strbuf_local(Aot *a, AotSym *s, NodeId init) {
    s->is_strbuf = true;
    fprintf(a->out, "    AotBuf *%s = aot_buf_new(", s->cname);
    if (init != BLOW_NONE) {
        AotType it;
        if (!aot_expr(a, init, &it)) return false;
    } else {
        fputs("\"\"", a->out);
    }
    fputs(");\n", a->out);
    return true;
}

bool aot_strbuf_assign(Aot *a, AstNode *n, AstNode *t, AotSym *s) {
    if (n->as.assign.op != TK_ASSIGN) {
        aot_error(a, n->span, "AOT string buffer supports only `=`");
        return false;
    }
    AstNode *v = &a->ast->nodes[n->as.assign.value];
    AstNode *lhs = v->kind == N_BINARY
        ? &a->ast->nodes[v->as.binary.lhs] : NULL;
    bool self = v->kind == N_BINARY &&
                (TokenKind)v->as.binary.op == TK_PLUS &&
                lhs && lhs->kind == N_IDENT &&
                lhs->as.ident.name == t->as.ident.name;
    AotType vt;
    if (self) {
        fprintf(a->out, "    aot_buf_append(%s, ", s->cname);
        if (!aot_expr(a, v->as.binary.rhs, &vt)) return false;
    } else {
        fprintf(a->out, "    aot_buf_set(%s, ", s->cname);
        if (!aot_expr(a, n->as.assign.value, &vt)) return false;
    }
    fputs(");\n", a->out);
    return true;
}
