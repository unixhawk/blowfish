#include <string.h>
#include "aot.h"
#include "token.h"
static const char *assign_op(TokenKind k) {
    switch (k) {
    case TK_ASSIGN: return "=";
    case TK_PLUS_EQ: return "+=";
    case TK_MINUS_EQ: return "-=";
    case TK_STAR_EQ: return "*=";
    case TK_SLASH_EQ: return "/=";
    case TK_PERCENT_EQ: return "%=";
    case TK_AMP_EQ: return "&=";
    case TK_PIPE_EQ: return "|=";
    case TK_CARET_EQ: return "^=";
    case TK_SHL_EQ: return "<<=";
    case TK_SHR_EQ: return ">>=";
    default: return NULL;
    }
}
static bool name_is(Aot *a, StrId id, const char *s) {
    uint32_t len = 0;
    const char *n = ast_str(a->ast, id, &len);
    size_t m = strlen(s);
    return len == m && memcmp(n, s, m) == 0;
}
static bool is_print(Aot *a, NodeId expr) {
    AstNode *n = &a->ast->nodes[expr];
    if (n->kind != N_CALL) return false;
    AstNode *c = &a->ast->nodes[n->as.call.callee];
    return c->kind == N_IDENT && name_is(a, c->as.ident.name, "print");
}
static bool emit_print(Aot *a, AstNode *call) {
    for (uint32_t i = 0; i < call->as.call.args.count; i++) {
        NodeId aid = a->ast->extra[call->as.call.args.start + i];
        NodeId eid = a->ast->nodes[aid].as.arg.value;
        if (i) fputs("    putchar(' ');\n", a->out);
        bool ok = false;
        AotType t = aot_infer(a, eid, &ok);
        if (!ok) {
            aot_error(a, a->ast->nodes[eid].span, "unsupported print value");
            return false;
        }
        if (t == AOT_DYN) { AotType e; fputs("    aot_dyn_print(", a->out); if (!aot_expr(a, eid, &e)) return false; fputs(");\n", a->out); continue; }
        if (t == AOT_INT) fputs("    printf(\"%lld\", (long long)(", a->out);
        else if (t == AOT_FLOAT) fputs("    printf(\"%g\", (double)(", a->out);
        else if (t == AOT_BOOL) fputs("    printf(\"%s\", (", a->out);
        else if (t == AOT_STRING) fputs("    printf(\"%s\", ", a->out);
        else {
            aot_error(a, a->ast->nodes[eid].span, "unsupported print value");
            return false;
        }
        AotType emitted;
        if (!aot_expr(a, eid, &emitted)) return false;
        if (t == AOT_INT || t == AOT_FLOAT) fputs("));\n", a->out);
        else if (t == AOT_BOOL) fputs(") ? \"true\" : \"false\");\n", a->out);
        else fputs(");\n", a->out);
    }
    fputs("    putchar('\\n');\n", a->out);
    return true;
}
bool aot_block(Aot *a, NodeId id) {
    AstNode *b = &a->ast->nodes[id];
    if (b->kind != N_BLOCK) return false;
    size_t mark = aot_mark(a);
    fputs("    {\n", a->out);
    for (uint32_t i = 0; i < b->as.block.stmts.count; i++) {
        NodeId sid = a->ast->extra[b->as.block.stmts.start + i];
        if (!aot_stmt(a, sid)) {
            aot_restore(a, mark);
            return false;
        }
    }
    fputs("    }\n", a->out);
    aot_restore(a, mark);
    return true;
}
bool aot_stmt(Aot *a, NodeId id) {
    AstNode *n = &a->ast->nodes[id];
    switch (n->kind) {
    case N_VAR: case N_VAL: case N_CONST: {
        AotType t = n->as.var.has_type ? aot_type(a, n->as.var.type) : AOT_BAD;
        AotType it = AOT_BAD; bool iok = true;
        if (n->as.var.init != BLOW_NONE) {
            it = aot_infer(a, n->as.var.init, &iok);
            if (!iok) {
                aot_error(a, n->span, "cannot infer local type");
                return false;
            }
        }
        if (t == AOT_BAD) t = it;
        if (t == AOT_BAD || t == AOT_VOID || t == AOT_NIL) { aot_error(a, n->span, "cannot infer local type"); return false; }
        AotSym *s = aot_declare(a, n->as.var.name, t); if (!s) return false;
        if (aot_is_strbuf_name(a, n->as.var.name) && t == AOT_STRING) {
            return aot_strbuf_local(a, s, n->as.var.init);
        }
        if (aot_is_class(t) && a->volatile_locals)
            return aot_emit_class_local(a, s, t, n->as.var.init);
        fprintf(a->out, "    %s%s %s = ", aot_ctype(a, t),
                a->volatile_locals ? " volatile" : "", s->cname);
        if (n->as.var.init != BLOW_NONE) {
            if (n->as.var.has_type || aot_is_iface(t) || aot_is_func(t)) {
                if (!aot_expr_as(a, n->as.var.init, t, &it)) return false;
            } else if (!aot_expr(a, n->as.var.init, &it)) return false;
        } else {
            if (aot_is_iface(t)) fputs("((AotIfaceVal){0})", a->out);
            else if (aot_is_func(t)) fputs("((AotFn){0})", a->out);
            else fputs(t == AOT_BOOL ? "false" : t == AOT_FLOAT ? "0.0"
                      : t == AOT_STRING ? "NULL"
                      : t == AOT_SELECT ? "((AotSelect){0})" : "0", a->out);
        }
        fputs(";\n", a->out); return true;
    }
    case N_ASSIGN: {
        bool fieldset = false; if (!aot_class_field_set(a, n, &fieldset)) return false; if (fieldset) return true;
        bool indexed = false; if (!aot_index_assign(a, n, &indexed)) return false; if (indexed) return true;
        AstNode *t = &a->ast->nodes[n->as.assign.target];
        const char *op = assign_op((TokenKind)n->as.assign.op);
        if (t->kind != N_IDENT || !op) { aot_error(a, n->span, "only local assignment is supported"); return false; }
        AotSym *s = aot_find(a, t->as.ident.name);
        if (!s) {
            aot_error(a, t->span, "unknown local in AOT core");
            return false;
        }
        if (s->is_strbuf) return aot_strbuf_assign(a, n, t, s);
        AotType vt;
        fprintf(a->out, "    %s%s %s ", s->is_ptr ? "*" : "", s->cname, op);
        if (!aot_expr_as(a, n->as.assign.value, s->type, &vt)) return false;
        fputs(";\n", a->out);
        return true;
    }
    case N_EXPR_STMT: {
        NodeId eid = n->as.expr_stmt.expr;
        if (is_print(a, eid)) return emit_print(a, &a->ast->nodes[eid]);
        bool pushed = false;
        if (!aot_list_push_call(a, &a->ast->nodes[eid], &pushed)) return false;
        if (pushed) return true;
        AotType t;
        fputs("    ", a->out);
        if (!aot_expr(a, eid, &t)) return false;
        fputs(";\n", a->out);
        return true;
    }
    case N_IF: {
        AotType t;
        fputs("    if (", a->out);
        if (!aot_expr(a, n->as.if_.cond, &t)) return false;
        fputs(") {\n", a->out);
        if (!aot_block(a, n->as.if_.then_block)) return false;
        fputs("    }", a->out);
        if (n->as.if_.has_else) {
            fputs(" else ", a->out);
            if (!aot_stmt(a, n->as.if_.else_stmt)) return false;
        }
        fputs("\n", a->out);
        return true;
    }
    case N_WHILE: {
        AotType t;
        fputs("    while (", a->out);
        if (!aot_expr(a, n->as.while_.cond, &t)) return false;
        fputs(") {\n", a->out);
        aot_loop_enter(a);
        if (!aot_block(a, n->as.while_.body)) return false;
        aot_loop_leave(a);
        fputs("    }\n", a->out);
        return true;
    }
    case N_BLOCK: return aot_block(a, id);
    case N_FOR: return aot_for(a, n);
    case N_REPEAT: return aot_repeat(a, n);
    case N_MATCH: return aot_match(a, n);
    case N_TRY: return aot_try_stmt(a, n);
    case N_THROW: return aot_throw_stmt(a, n);
    case N_BREAK:
        aot_unwind_to(a, a->nloops ? a->loop_try[a->nloops - 1] : 0);
        fputs("    break;\n", a->out);
        return true;
    case N_CONTINUE:
        aot_unwind_to(a, a->nloops ? a->loop_try[a->nloops - 1] : 0);
        fputs("    continue;\n", a->out);
        return true;
    case N_RETURN:
        aot_unwind_to(a, 0);
        fputs("    return", a->out);
        if (n->as.ret.value != BLOW_NONE) {
            AotType t;
            fputc(' ', a->out);
            if (!aot_expr_as(a, n->as.ret.value, a->current_ret, &t)) {
                return false;
            }
        }
        fputs(";\n", a->out);
        return true;
    default: {
        char msg[64];
        snprintf(msg, sizeof(msg), "statement kind %d not supported", (int)n->kind);
        aot_error(a, n->span, msg); return false;
    }
    }
}
