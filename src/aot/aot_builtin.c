#include <stdio.h>
#include <string.h>

#include "aot.h"

static bool is_name(Aot *a, StrId id, const char *s) {
    uint32_t len = 0;
    const char *n = ast_str(a->ast, id, &len);
    size_t m = strlen(s);
    return len == m && memcmp(n, s, m) == 0;
}

bool aot_builtin_name(Aot *a, StrId id) {
    return is_name(a, id, "print") || is_name(a, id, "len") ||
           is_name(a, id, "str");
}

bool aot_builtin_call(Aot *a, AstNode *n, AotType *type, bool *handled) {
    *handled = false;
    AstNode *c = &a->ast->nodes[n->as.call.callee];
    if (c->kind != N_IDENT) return true;
    if (!is_name(a, c->as.ident.name, "len") &&
        !is_name(a, c->as.ident.name, "str")) {
        return true;
    }
    *handled = true;
    if (n->as.call.args.count != 1) {
        aot_error(a, n->span, "builtin expects one argument");
        return false;
    }
    NodeId aid = a->ast->extra[n->as.call.args.start];
    NodeId eid = a->ast->nodes[aid].as.arg.value;
    AotType at;
    if (is_name(a, c->as.ident.name, "len")) {
        AstNode *en = &a->ast->nodes[eid];
        if (en->kind == N_IDENT) {
            AotSym *s = aot_find(a, en->as.ident.name);
            if (s && s->is_strbuf) {
                fprintf(a->out, "aot_buf_len(%s)", s->cname);
                *type = AOT_INT;
                return true;
            }
        }
        bool lok = false;
        AotType lt = aot_infer(a, eid, &lok);
        if (lok && aot_is_map(lt)) {
            fputs("((int64_t)(", a->out);
            if (!aot_expr(a, eid, &at)) return false;
            fputs(")->len)", a->out);
        } else if (lok && aot_is_list(lt)) {
            fputs("((int64_t)(", a->out);
            if (!aot_expr(a, eid, &at)) return false;
            fputs(")->len)", a->out);
        } else {
            fputs("((int64_t)strlen(", a->out);
            if (!aot_expr(a, eid, &at)) return false;
            fputs("))", a->out);
        }
        *type = AOT_INT;
        return true;
    }
    bool ok = false;
    at = aot_infer(a, eid, &ok);
    if (!ok) {
        aot_error(a, n->span, "str value not supported");
        return false;
    }
    if (at == AOT_INT) fputs("aot_str_i64(", a->out);
    else if (at == AOT_FLOAT) fputs("aot_str_f64(", a->out);
    else if (at == AOT_BOOL) fputs("aot_str_bool(", a->out);
    else if (at == AOT_STRING) fputs("(", a->out);
    else {
        aot_error(a, n->span, "str value not supported");
        return false;
    }
    if (!aot_expr(a, eid, &at)) return false;
    fputc(')', a->out);
    *type = AOT_STRING;
    return true;
}

bool aot_string_binary(Aot *a, AstNode *n, TokenKind op, AotType l, AotType r,
                       AotType *type, bool *handled) {
    *handled = false;
    if (op == TK_PLUS && (l == AOT_STRING || r == AOT_STRING)) {
        fputs("aot_concat(", a->out);
        if (!aot_expr(a, n->as.binary.lhs, &l)) return false;
        fputs(", ", a->out);
        if (!aot_expr(a, n->as.binary.rhs, &r)) return false;
        fputc(')', a->out);
        *type = AOT_STRING;
        *handled = true;
        return true;
    }
    if ((op == TK_EQ_EQ || op == TK_BANG_EQ) && l == AOT_STRING &&
        r == AOT_STRING) {
        fputs("(strcmp(", a->out);
        if (!aot_expr(a, n->as.binary.lhs, &l)) return false;
        fputs(", ", a->out);
        if (!aot_expr(a, n->as.binary.rhs, &r)) return false;
        fprintf(a->out, ") %s 0)", op == TK_EQ_EQ ? "==" : "!=");
        *type = AOT_BOOL;
        *handled = true;
    }
    return true;
}
