#include "parser_internal.h"
int bin_prec(TokenKind k) {
    switch (k) {
    case TK_OR_OR: return 1;
    case TK_AND_AND: return 2;
    case TK_EQ_EQ:
    case TK_BANG_EQ:
    case TK_LT:
    case TK_LE:
    case TK_GT:
    case TK_GE: return 3;
    case TK_PIPE: return 4;
    case TK_CARET: return 5;
    case TK_AMP: return 6;
    case TK_SHL:
    case TK_SHR: return 7;
    case TK_PLUS:
    case TK_MINUS: return 8;
    case TK_STAR:
    case TK_SLASH:
    case TK_PERCENT: return 9;
    default: return 0;
    }
}

NodeId make_unary(P *p, BlowfishSpan span, uint16_t op, NodeId operand) {
    NodeId id = ast_add(p->ast, N_UNARY, span);
    AstNode *n = ast_node(p->ast, id);
    n->as.unary.op = op;
    n->as.unary.operand = operand;
    return id;
}

NodeId make_binary(P *p, BlowfishSpan span, uint16_t op, NodeId lhs,
                          NodeId rhs) {
    NodeId id = ast_add(p->ast, N_BINARY, span);
    AstNode *n = ast_node(p->ast, id);
    n->as.binary.op = op;
    n->as.binary.lhs = lhs;
    n->as.binary.rhs = rhs;
    return id;
}

NodeId parse_postfix(P *p) {
    NodeId e = parse_primary(p);

    for (;;) {
        if (at(p, TK_DOT)) {
            BlowfishSpan span = p->cur.span;
            advance(p);
            StrId name = expect_ident(p);
            NodeId id = ast_add(p->ast, N_MEMBER, span);
            AstNode *n = ast_node(p->ast, id);
            n->as.member.object = e;
            n->as.member.name = name;
            e = id;
        } else if (at(p, TK_LBRACKET)) {
            BlowfishSpan span = p->cur.span;
            advance(p);
            NodeId index = parse_expr(p);
            expect(p, TK_RBRACKET, "E0102", "`]`");
            NodeId id = ast_add(p->ast, N_INDEX, span);
            AstNode *n = ast_node(p->ast, id);
            n->as.index.object = e;
            n->as.index.index = index;
            e = id;
        } else if (at(p, TK_LPAREN)) {
            BlowfishSpan span = p->cur.span;
            AstNode *cal = ast_node(p->ast, e);
            bool layout = cal->kind == N_IDENT;
            if (layout) {
                uint32_t ln = 0;
                const char *ls = ast_str(p->ast, cal->as.ident.name, &ln);
                layout = (ln == 7 && memcmp(ls, "size_of", 7) == 0) ||
                         (ln == 8 && memcmp(ls, "align_of", 8) == 0) ||
                         (ln == 9 && memcmp(ls, "offset_of", 9) == 0);
            }
            IdRange args = layout ? parse_layout_args(p) : parse_args(p);
            NodeId id = ast_add(p->ast, N_CALL, span);
            AstNode *n = ast_node(p->ast, id);
            n->as.call.callee = e;
            n->as.call.args = args;
            e = id;
        } else {
            break;
        }
    }

    return e;
}

static NodeId parse_unary_inner(P *p) {
    switch (p->cur.kind) {
    case TK_MINUS:
    case TK_BANG:
    case TK_TILDE:
    case TK_KW_REF:
    case TK_KW_SPAWN:
    case TK_KW_THREAD: {
        uint16_t op = (uint16_t)p->cur.kind;
        BlowfishSpan span = p->cur.span;
        advance(p);
        return make_unary(p, span, op, parse_unary(p));
    }
    default:
        break;
    }

    return parse_postfix(p);
}

NodeId parse_unary(P *p) {
    if (!enter_depth(p)) {
        return ast_add(p->ast, N_ERROR, p->cur.span);
    }
    NodeId e = parse_unary_inner(p);
    leave_depth(p);
    return e;
}

/* `as` binds looser than unary operators: `-a as u8` is `(-a) as u8`. */
NodeId parse_cast(P *p) {
    NodeId e = parse_unary(p);

    while (at(p, TK_KW_AS)) {
        BlowfishSpan span = p->cur.span;
        advance(p);
        TypeId type = parse_type(p);
        NodeId id = ast_add(p->ast, N_CAST, span);
        AstNode *n = ast_node(p->ast, id);
        n->as.cast.value = e;
        n->as.cast.type = type;
        e = id;
    }

    return e;
}

NodeId parse_bin(P *p, int min_prec) {
    NodeId lhs = parse_cast(p);

    for (;;) {
        int prec = bin_prec(p->cur.kind);
        if (prec < min_prec) {
            break;
        }
        uint16_t op = (uint16_t)p->cur.kind;
        BlowfishSpan span = p->cur.span;
        advance(p);
        NodeId rhs = parse_bin(p, prec + 1);
        lhs = make_binary(p, span, op, lhs, rhs);
    }

    return lhs;
}

static NodeId parse_expr_inner(P *p) {
    NodeId lhs = parse_bin(p, 1);

    if (at(p, TK_DOT_DOT) || at(p, TK_DOT_DOT_EQ)) {
        bool inclusive = at(p, TK_DOT_DOT_EQ);
        BlowfishSpan span = p->cur.span;
        advance(p);
        NodeId rhs = parse_bin(p, 1);
        NodeId id = ast_add(p->ast, N_RANGE, span);
        AstNode *n = ast_node(p->ast, id);
        n->as.range.lo = lhs;
        n->as.range.hi = rhs;
        n->as.range.inclusive = inclusive;
        return id;
    }

    return lhs;
}

NodeId parse_expr(P *p) {
    if (!enter_depth(p)) {
        return ast_add(p->ast, N_ERROR, p->cur.span);
    }
    NodeId e = parse_expr_inner(p);
    leave_depth(p);
    return e;
}

/* ─────────────────────────── statements ───────────────────────── */

