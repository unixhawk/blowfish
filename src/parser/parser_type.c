#include "parser_internal.h"
TypeId make_type(P *p, NodeKind kind, BlowfishSpan span, TypeId inner,
                        StrId name, bool is_volatile) {
    NodeId id = ast_add(p->ast, kind, span);
    AstNode *n = ast_node(p->ast, id);
    n->as.type.kind = kind;
    n->as.type.inner = inner;
    n->as.type.name = name;
    n->as.type.is_volatile = is_volatile;
    return id;
}

static TypeId parse_type_inner(P *p) {
    BlowfishSpan span = p->cur.span;
    switch (p->cur.kind) {
    case TK_KW_PTR: {
        advance(p);
        bool vol = match(p, TK_KW_VOLATILE);
        TypeId inner = parse_type(p);
        return make_type(p, N_TYPE_PTR, span, inner, 0, vol);
    }
    case TK_KW_REF:
        advance(p);
        return make_type(p, N_TYPE_REF, span, parse_type(p), 0, false);
    case TK_KW_SLICE:
        advance(p);
        return make_type(p, N_TYPE_SLICE, span, parse_type(p), 0, false);
    case TK_KW_ATOM:
        advance(p);
        return make_type(p, N_TYPE_ATOM, span, parse_type(p), 0, false);
    case TK_KW_BOOL:
    case TK_KW_STRING:
    case TK_KW_LIST:
    case TK_KW_MAP:
    case TK_KW_ANY:
    case TK_KW_TASK:
    case TK_KW_THREAD:
    case TK_KW_CHANNEL:
    case TK_KW_I8:
    case TK_KW_I16:
    case TK_KW_I32:
    case TK_KW_I64:
    case TK_KW_U8:
    case TK_KW_U16:
    case TK_KW_U32:
    case TK_KW_U64:
    case TK_KW_USIZE:
    case TK_KW_F32:
    case TK_KW_F64:
    case TK_IDENT: {
        StrId name =
            ast_str_add(p->ast, p->cur.start, (uint32_t)p->cur.len);
        advance(p);
        return make_type(p, N_TYPE_BASE, span, BLOW_NONE, name, false);
    }
    default:
        diag_here(p, "E0102", span, "expected type, found %s",
                  token_kind_name(p->cur.kind));
        return make_type(p, N_TYPE_BASE, span, BLOW_NONE,
                         ast_str_add(p->ast, "?", 1), false);
    }
}

TypeId parse_type(P *p) {
    if (!enter_depth(p)) {
        return make_type(p, N_TYPE_BASE, p->cur.span, BLOW_NONE,
                         ast_str_add(p->ast, "?", 1), false);
    }
    TypeId t = parse_type_inner(p);
    leave_depth(p);
    return t;
}

/* ───────────────────────────── expressions ──────────────────────── */

