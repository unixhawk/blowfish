#include "parser_internal.h"
NodeId parse_var_decl(P *p) {
    BlowfishSpan span = p->cur.span;
    NodeKind kind = N_VAL;
    if (at(p, TK_KW_VAR)) {
        kind = N_VAR;
    } else if (at(p, TK_KW_CONST)) {
        kind = N_CONST;
    }
    advance(p);

    StrId name = expect_ident(p);

    TypeId type = BLOW_NONE;
    bool has_type = false;
    if (match(p, TK_COLON)) {
        type = parse_type(p);
        has_type = true;
    }

    if (kind == N_CONST && !has_type) {
        diag_here(p, "E0102", span, "`const` requires an explicit type");
    }

    expect(p, TK_ASSIGN, "E0102", "`=`");
    NodeId init = parse_expr(p);

    NodeId id = ast_add(p->ast, kind, span);
    AstNode *n = ast_node(p->ast, id);
    n->as.var.name = name;
    n->as.var.type = type;
    n->as.var.has_type = has_type;
    n->as.var.init = init;
    return id;
}

NodeId parse_func_decl(P *p) {
    BlowfishSpan span = p->cur.span;
    advance(p); /* func / fn */

    StrId name = expect_ident(p);
    IdRange params = parse_params(p);

    TypeId ret = BLOW_NONE;
    bool has_ret = false;
    if (match(p, TK_COLON)) {
        ret = parse_type(p);
        has_ret = true;
    }

    NodeId body = BLOW_NONE;
    NodeId body_expr = BLOW_NONE;
    bool expr_body = false;

    if (at(p, TK_LBRACE)) {
        body = parse_block(p);
    } else if (match(p, TK_ASSIGN)) {
        expr_body = true;
        body_expr = parse_expr(p);
    } else {
        diag_here(p, "E0102", p->cur.span,
                  "expected function body, found %s",
                  token_kind_name(p->cur.kind));
        body = empty_block(p, span);
    }

    NodeId id = ast_add(p->ast, N_FUNC, span);
    AstNode *n = ast_node(p->ast, id);
    n->as.func.name = name;
    n->as.func.params = params;
    n->as.func.ret = ret;
    n->as.func.has_ret = has_ret;
    n->as.func.body = body;
    n->as.func.body_expr = body_expr;
    n->as.func.expr_body = expr_body;
    return id;
}

NodeId parse_decl(P *p) {
    bool had_pub = match(p, TK_KW_PUB);

    bool repr_c = false;
    bool device = false;
    bool is_vol = false;
    bool has_endian = false;
    bool endian_big = false;
    bool had_annotation = false;

    if (at(p, TK_AT)) {
        had_annotation = true;
        parse_annotations(p, &repr_c, &device, &is_vol, &has_endian,
                          &endian_big);
        skip_newlines(p);
    }

    if (had_annotation && !at(p, TK_KW_CLASS)) {
        diag_here(p, "E0102", p->cur.span,
                  "annotations apply only to `class`");
    }
    if (had_pub) {
        switch (p->cur.kind) {
        case TK_KW_FUNC:
        case TK_KW_FN:
        case TK_KW_CLASS:
        case TK_KW_ENUM:
        case TK_KW_INTERFACE:
            break;
        default:
            diag_here(p, "E0102", p->cur.span,
                      "`pub` applies only to functions, classes, enums and "
                      "interfaces");
            break;
        }
    }

    switch (p->cur.kind) {
    case TK_KW_USE:
        return parse_use(p);
    case TK_KW_VAL:
    case TK_KW_VAR:
    case TK_KW_CONST:
        return parse_var_decl(p);
    case TK_KW_FUNC:
    case TK_KW_FN:
        return parse_func_decl(p);
    case TK_KW_CLASS:
        return parse_class(p, repr_c, device, is_vol, has_endian, endian_big);
    case TK_KW_ENUM:
        return parse_enum(p);
    case TK_KW_INTERFACE:
        return parse_interface(p);
    case TK_KW_EXTERN:
        return parse_extern(p);
    case TK_KW_NATIVE:
        return parse_native(p);
    default: {
        BlowfishSpan span = p->cur.span;
        if (had_annotation) {
            diag_here(p, "E0102", span,
                      "annotations apply only to `class`");
        } else {
            diag_here(p, "E0102", span,
                      "declaration not implemented in this build: %s",
                      token_kind_name(p->cur.kind));
        }
        advance(p);
        sync_stmt(p);
        return ast_add(p->ast, N_ERROR, span);
    }
    }
}

/* ───────────────────────────── program ─────────────────────────── */

