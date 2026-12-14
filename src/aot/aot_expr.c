#include <stdlib.h>
#include <string.h>

#include "aot.h"
#include "token.h"

static const char *bin_op(TokenKind k) {
    switch (k) {
    case TK_PLUS: return "+";
    case TK_MINUS: return "-";
    case TK_STAR: return "*";
    case TK_SLASH: return "/";
    case TK_PERCENT: return "%";
    case TK_AMP: return "&";
    case TK_PIPE: return "|";
    case TK_CARET: return "^";
    case TK_SHL: return "<<";
    case TK_SHR: return ">>";
    case TK_EQ_EQ: return "==";
    case TK_BANG_EQ: return "!=";
    case TK_LT: return "<";
    case TK_LE: return "<=";
    case TK_GT: return ">";
    case TK_GE: return ">=";
    case TK_AND_AND: return "&&";
    case TK_OR_OR: return "||";
    default: return NULL;
    }
}

static bool bin_bool(TokenKind k) {
    return k == TK_EQ_EQ || k == TK_BANG_EQ || k == TK_LT || k == TK_LE ||
           k == TK_GT || k == TK_GE || k == TK_AND_AND || k == TK_OR_OR;
}

void aot_emit_string(Aot *a, StrId id) {
    uint32_t len = 0;
    const char *s = ast_str(a->ast, id, &len);
    fputc('"', a->out);
    for (uint32_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)s[i];
        if (c == '"' || c == '\\') fprintf(a->out, "\\%c", c);
        else if (c == '\n') fputs("\\n", a->out);
        else if (c == '\r') fputs("\\r", a->out);
        else if (c == '\t') fputs("\\t", a->out);
        else if (c >= 32 && c < 127) fputc(c, a->out);
        else fprintf(a->out, "\\%03o", c);
    }
    fputc('"', a->out);
}
static bool literal(Aot *a, AstNode *n, AotType *type) {
    char tmp[128];
    uint32_t len = 0;
    const char *s = ast_str(a->ast, n->as.literal.text, &len);
    if (len >= sizeof(tmp)) {
        aot_error(a, n->span, "literal is too long");
        return false;
    }
    memcpy(tmp, s, len);
    tmp[len] = '\0';
    if (n->kind == N_INT) {
        fprintf(a->out, "((int64_t)%lld)", (long long)strtoll(tmp, NULL, 0));
        *type = AOT_INT;
    } else if (n->kind == N_FLOAT) {
        fprintf(a->out, "((double)%s)", tmp);
        *type = AOT_FLOAT;
    } else {
        aot_emit_string(a, n->as.literal.text);
        *type = AOT_STRING;
    }
    return true;
}
bool aot_expr(Aot *a, NodeId id, AotType *type) {
    AstNode *n = &a->ast->nodes[id];
    switch (n->kind) {
    case N_INT:
    case N_FLOAT:
    case N_STRING:
        return literal(a, n, type);
    case N_BOOL:
        fprintf(a->out, "%s", n->as.literal.boolean ? "true" : "false");
        *type = AOT_BOOL;
        return true;
    case N_IDENT: {
        AotSym *s = aot_find(a, n->as.ident.name);
        if (!s) {
            aot_error(a, n->span, "unknown local in AOT core");
            return false;
        }
        fputs(s->cname, a->out);
        *type = s->type;
        return true;
    }
    case N_UNARY: {
        TokenKind op = (TokenKind)n->as.unary.op;
        AotType t;
        if (op == TK_MINUS || op == TK_BANG || op == TK_TILDE) {
            fprintf(a->out, "(%s", op == TK_MINUS ? "-" : op == TK_BANG ? "!" : "~");
            if (!aot_expr(a, n->as.unary.operand, &t)) return false;
            fputc(')', a->out);
            *type = op == TK_BANG ? AOT_BOOL : t;
            return true;
        }
        aot_error(a, n->span, "unsupported unary operator");
        return false;
    }
    case N_BINARY: {
        TokenKind op = (TokenKind)n->as.binary.op;
        const char *opn = bin_op(op);
        bool ok = true;
        AotType l = aot_infer(a, n->as.binary.lhs, &ok);
        AotType r = ok ? aot_infer(a, n->as.binary.rhs, &ok) : AOT_BAD;
        if (!ok || !opn) {
            aot_error(a, n->span, "unsupported binary operator");
            return false;
        }
        bool handled = false;
        if (!aot_string_binary(a, n, op, l, r, type, &handled)) return false;
        if (handled) return true;
        fputc('(', a->out);
        if (!aot_expr(a, n->as.binary.lhs, &l)) return false;
        fprintf(a->out, " %s ", opn);
        if (!aot_expr(a, n->as.binary.rhs, &r)) return false;
        fputc(')', a->out);
        *type = bin_bool(op) ? AOT_BOOL : (l == AOT_FLOAT || r == AOT_FLOAT) ? AOT_FLOAT : AOT_INT;
        return true;
    }
    case N_MEMBER:
        return aot_enum_member(a, n, type) || aot_class_field(a, n, type);
    case N_CALL: {
        if (n->as.call.callee >= a->ast->node_count) return false;
        AstNode *c = &a->ast->nodes[n->as.call.callee];
        if (c->kind == N_IDENT && aot_find_class(a, c->as.ident.name)) {
            return aot_class_constructor(a, n, type);
        }
        bool handled = false;
        if (!aot_enum_construct(a, n, type, &handled)) return false;
        if (handled) return true;
        handled = false;
        if (!aot_iface_method_call(a, n, type, &handled)) return false;
        if (handled) return true;
        handled = false;
        if (!aot_class_method_call(a, n, type, &handled)) return false;
        if (handled) return true;
        handled = false;
        if (!aot_map_call(a, n, type, &handled)) return false;
        if (handled) return true;
        if (c->kind != N_IDENT) {
            aot_error(a, n->span, "only named functions are supported");
            return false;
        }
        bool builtin = false;
        if (!aot_builtin_call(a, n, type, &builtin)) return false;
        if (builtin) return true;
        int fi = aot_find_func(a, c->as.ident.name);
        if (fi < 0) {
            aot_error(a, n->span, "unknown or unsupported function");
            return false;
        }
        fprintf(a->out, "%s(", a->fname[fi]);
        AstNode *fn = &a->ast->nodes[a->funcs[fi]];
        for (uint32_t i = 0; i < n->as.call.args.count; i++) {
            NodeId aid = a->ast->extra[n->as.call.args.start + i];
            AstNode *arg = &a->ast->nodes[aid];
            AotType t;
            AotType want = AOT_BAD;
            if (i < fn->as.func.params.count) {
                NodeId pid = a->ast->extra[fn->as.func.params.start + i];
                want = aot_type(a, a->ast->nodes[pid].as.param.type);
            }
            if (i) fputs(", ", a->out);
            if (want != AOT_BAD) {
                if (!aot_expr_as(a, arg->as.arg.value, want, &t)) return false;
            } else if (!aot_expr(a, arg->as.arg.value, &t)) return false;
        }
        fputc(')', a->out);
        *type = a->fret[fi];
        return true;
    }
    case N_LIST: case N_MAP:
        return aot_list_literal(a, n, type);
    case N_INDEX:
        return aot_index_expr(a, n, type);
    case N_CAST: {
        AotType target = aot_type(a, n->as.cast.type);
        AotType src;
        if (target != AOT_INT && target != AOT_FLOAT) {
            aot_error(a, n->span, "AOT core supports numeric casts only"); return false;
        }
        fprintf(a->out, "((%s)", aot_ctype(a, target));
        if (!aot_expr(a, n->as.cast.value, &src)) return false;
        fputc(')', a->out);
        *type = target;
        return true;
    }
    default:
        aot_error(a, n->span, "expression not supported by the AOT core");
        return false;
    }
}
