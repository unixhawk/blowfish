#include <stdlib.h>
#include <string.h>

#include "aot.h"
#include "token.h"

AotType aot_type(Aot *a, TypeId t) {
    if (t == BLOW_NONE) return AOT_VOID;
    if (t >= a->ast->node_count) return AOT_BAD;
    AstNode *n = &a->ast->nodes[t];
    if (n->kind != N_TYPE_BASE) return AOT_BAD;
    uint32_t len = 0;
    const char *src = ast_str(a->ast, n->as.type.name, &len);
    char s[32];
    if (len >= sizeof(s)) return AOT_BAD;
    memcpy(s, src, len);
    s[len] = '\0';
    if (!strcmp(s, "bool")) return AOT_BOOL;
    if (!strcmp(s, "f32") || !strcmp(s, "f64")) return AOT_FLOAT;
    if (!strcmp(s, "string")) return AOT_STRING;
    AotClass *c = aot_find_class(a, n->as.type.name);
    if (c) return (AotType)(AOT_CLASS_BASE + (int)(c - a->classes));
    AotEnum *en = aot_find_enum(a, n->as.type.name);
    if (en) return aot_enum_type(a, en);
    AotIface *in = aot_find_iface(a, n->as.type.name); if (in) return aot_iface_type(a, in);
    if (!strcmp(s, "i8") || !strcmp(s, "i16") || !strcmp(s, "i32") ||
        !strcmp(s, "i64") || !strcmp(s, "u8") || !strcmp(s, "u16") ||
        !strcmp(s, "u32") || !strcmp(s, "u64") || !strcmp(s, "usize")) {
        return AOT_INT;
    }
    return AOT_BAD;
}

AotSym *aot_find(Aot *a, StrId name) {
    for (size_t i = a->nsyms; i > 0; i--) {
        if (a->syms[i - 1].name == name) return &a->syms[i - 1];
    }
    return NULL;
}

AotSym *aot_declare(Aot *a, StrId name, AotType type) {
    if (a->nsyms == a->csyms) {
        size_t cap = a->csyms ? a->csyms * 2 : 8;
        AotSym *p = (AotSym *)realloc(a->syms, cap * sizeof(AotSym));
        if (!p) return NULL;
        a->syms = p;
        a->csyms = cap;
    }
    AotSym *s = &a->syms[a->nsyms++];
    s->name = name;
    s->type = type;
    snprintf(s->cname, sizeof(s->cname), "v%u", a->vcounter++);
    s->is_ptr = false;
    return s;
}

size_t aot_mark(Aot *a) { return a->nsyms; }
void aot_restore(Aot *a, size_t mark) { a->nsyms = mark; }

int aot_find_func(Aot *a, StrId name) {
    for (uint32_t i = 0; i < a->nfuncs; i++) {
        AstNode *f = &a->ast->nodes[a->funcs[i]];
        if (f->as.func.name == name) return (int)i;
    }
    return -1;
}

void aot_error(Aot *a, BlowfishSpan span, const char *msg) {
    BlowDiagnostic *d = diag_add(a->diags, BLOW_SEV_ERROR, "E0400", span);
    snprintf(d->message, sizeof(d->message), "aot: %s", msg);
    a->errors++;
}

static bool emit_func(Aot *a, uint32_t i) {
    AstNode *f = &a->ast->nodes[a->funcs[i]];
    a->vcounter = 0; a->nsyms = 0; a->current_ret = a->fret[i];
    a->ntry = 0; a->nloops = 0;
    fprintf(a->out, "static %s %s(", aot_ctype(a, a->fret[i]), a->fname[i]);
    for (uint32_t k = 0; k < f->as.func.params.count; k++) {
        NodeId pid = a->ast->extra[f->as.func.params.start + k];
        AstNode *p = &a->ast->nodes[pid];
        AotType t = aot_type(a, p->as.param.type);
        if (t == AOT_BAD) {
            aot_error(a, p->span, "unsupported parameter type");
            return false;
        }
        AotSym *s = aot_declare(a, p->as.param.name, t);
        if (!s) return false;
        fprintf(a->out, "%s%s %s", k ? ", " : "", aot_ctype(a, t), s->cname);
    }
    fprintf(a->out, ") {\n");
    bool ok;
    if (f->as.func.expr_body) {
        AotType t;
        fprintf(a->out, "    return ");
        ok = aot_expr(a, f->as.func.body_expr, &t);
        fprintf(a->out, ";\n");
    } else {
        ok = aot_block(a, f->as.func.body);
    }
    fprintf(a->out, "}\n\n");
    return ok;
}

bool aot_emit(Ast *ast, NodeId program, FILE *out, DiagList *diags) {
    Aot a;
    memset(&a, 0, sizeof(a));
    a.ast = ast;
    a.out = out;
    a.diags = diags;
    AstNode *prog = &ast->nodes[program];
    if (!aot_collect_enums(&a, program) || !aot_collect_classes(&a, program) ||
        !aot_collect_ifaces(&a, program)) {
        free(a.syms); return false;
    }
    fprintf(out, "#include <stdint.h>\n#include <stdbool.h>\n"
                 "#include <stdio.h>\n#include <stdlib.h>\n#include <string.h>\n\n"
                 "typedef struct { void *data; size_t len, cap, esz; } AotList;\n"
                 "typedef struct { int64_t tag; int64_t i; double f; const char *s; } AotEnumVal;\n"
                 "static AotList aot_list_lit(const void *v, size_t n, size_t esz) {\n"
                 "    AotList l; l.len = l.cap = n; l.esz = esz; l.data = malloc((n ? n : 1) * esz);\n"
                 "    if (n) memcpy(l.data, v, n * esz); return l;\n"
                 "}\n"
                 "static void aot_list_push(AotList *l, const void *v) {\n"
                 "    if (l->len == l->cap) { l->cap = l->cap ? l->cap * 2 : 4; l->data = realloc(l->data, l->cap * l->esz); }\n"
                 "    memcpy((char *)l->data + l->len * l->esz, v, l->esz); l->len++;\n"
                 "}\n"
                 "static void *aot_list_at(AotList *l, int64_t i) { return (char *)l->data + i * l->esz; }\n\n"
                 "static char *aot_concat(const char *a, const char *b) {\n"
                 "    size_t la = strlen(a), lb = strlen(b);\n"
                 "    char *r = (char *)malloc(la + lb + 1);\n"
                 "    memcpy(r, a, la); memcpy(r + la, b, lb + 1);\n"
                 "    return r;\n"
                 "}\n"
                 "static char *aot_str_i64(int64_t v) {\n"
                 "    char tmp[32]; int n = snprintf(tmp, sizeof tmp, \"%%lld\", (long long)v);\n"
                 "    char *r = (char *)malloc((size_t)n + 1); memcpy(r, tmp, (size_t)n + 1); return r;\n"
                 "}\n"
                 "static char *aot_str_f64(double v) {\n"
                 "    char tmp[64]; int n = snprintf(tmp, sizeof tmp, \"%%g\", v);\n"
                 "    char *r = (char *)malloc((size_t)n + 1); memcpy(r, tmp, (size_t)n + 1); return r;\n"
                 "}\n"
                 "static char *aot_str_bool(bool v) { return (char *)(v ? \"true\" : \"false\"); }\n\n");
    aot_emit_try_support(&a); aot_emit_map_support(&a);
    aot_emit_structs(&a); aot_emit_iface_structs(&a);
    if (!aot_collect_methods(&a)) { free(a.syms); return false; }
    for (uint32_t i = 0; i < prog->as.program.decls.count; i++) {
        NodeId id = ast->extra[prog->as.program.decls.start + i];
        AstNode *n = &ast->nodes[id];
        if (n->kind == N_FUNC && a.nfuncs < 64) {
            snprintf(a.fname[a.nfuncs], sizeof(a.fname[0]), "fn%u", a.nfuncs);
            a.fret[a.nfuncs] = n->as.func.has_ret ? aot_type(&a, n->as.func.ret) : AOT_VOID;
            a.funcs[a.nfuncs++] = id;
        }
    }
    for (uint32_t i = 0; i < a.nfuncs; i++) {
        AstNode *f = &ast->nodes[a.funcs[i]];
        fprintf(out, "static %s %s(", aot_ctype(&a, a.fret[i]), a.fname[i]);
        for (uint32_t k = 0; k < f->as.func.params.count; k++) {
            NodeId pid = ast->extra[f->as.func.params.start + k];
            AstNode *p = &ast->nodes[pid];
            AotType t = aot_type(&a, p->as.param.type);
            fprintf(out, "%s%s", k ? ", " : "", aot_ctype(&a, t));
        }
        if (!f->as.func.params.count) fprintf(out, "void");
        fprintf(out, ");\n");
    }
    fprintf(out, "\n");
    aot_emit_method_protos(&a); aot_emit_iface_protos(&a); fprintf(out, "\n");
    for (uint32_t i = 0; i < a.nfuncs; i++) {
        if (!emit_func(&a, i)) {
            free(a.syms);
            return false;
        }
    }
    if (!aot_emit_methods(&a) || !aot_emit_iface_defs(&a)) {
        free(a.syms);
        return false;
    }
    a.vcounter = 0; a.nsyms = 0; a.current_ret = AOT_VOID;
    a.ntry = 0; a.nloops = 0;
    fprintf(out, "int main(void) {\n");
    bool ok = true;
    for (uint32_t i = 0; i < prog->as.program.decls.count && ok; i++) {
        NodeId id = ast->extra[prog->as.program.decls.start + i];
        AstNode *n = &ast->nodes[id];
        if (n->kind == N_FUNC || n->kind == N_CLASS || n->kind == N_ENUM ||
            n->kind == N_INTERFACE) continue;
        if (n->kind == N_USE || n->kind == N_EXTERN ||
            n->kind == N_NATIVE) {
            aot_error(&a, n->span, "declaration not supported by the AOT core");
            ok = false;
            break;
        }
        ok = aot_stmt(&a, id);
    }
    fprintf(out, "    return 0;\n}\n");
    free(a.syms);
    return ok && a.errors == 0;
}
