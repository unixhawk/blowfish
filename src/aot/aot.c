#include <stdlib.h>
#include <string.h>

#include "aot.h"
#include "token.h"

AotType aot_type(Aot *a, TypeId t) {
    if (t == BLOW_NONE) return AOT_VOID;
    if (t >= a->ast->node_count) return AOT_BAD;
    AstNode *n = &a->ast->nodes[t];
    if (n->kind == N_TYPE_ATOM) {
        return aot_atom_of(aot_type(a, n->as.type.inner));
    }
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
    if (!strcmp(s, "channel")) return AOT_CHAN;
    if (!strcmp(s, "Shared")) return AOT_SHARED;
    if (!strcmp(s, "void")) return AOT_VOID;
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
    AotType fn = AOT_BAD;
    if (aot_named_type(a, n->as.type.name, &fn)) return fn;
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
    s->is_ptr = false; s->is_strbuf = false;
    s->cap_kind = -1;
    s->cap_slot = 0;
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
    a->volatile_locals = aot_has_try(a, f->as.func.body);
    if (!f->as.func.expr_body) aot_plan_strbufs(a, f->as.func.body);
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
        !aot_collect_ifaces(&a, program) || !aot_collect_ffi(&a, program)) {
        free(a.syms); return false;
    }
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
    if (!aot_collect_fn(&a, program)) { free(a.syms); return false; }
    aot_emit_arena(&a);
    aot_emit_prelude(&a);
    aot_emit_strbuf_support(&a);
    aot_emit_try_support(&a);
    aot_emit_map_support(&a);
    aot_emit_atom_support(&a);
    aot_emit_thread_support(&a);
    aot_emit_channel_support(&a); aot_emit_select_support(&a);
    aot_emit_fn_support(&a);
    aot_emit_shared_support(&a);
    aot_emit_task_support(&a);
    aot_emit_structs(&a); aot_emit_iface_structs(&a);
    aot_emit_ffi_protos(&a);
    aot_emit_native(&a, program);
    fputc('\n', out);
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
    aot_emit_fn_protos(&a); fprintf(out, "\n");
    aot_emit_fn_wraps(&a);
    aot_emit_thread_wrappers(&a);
    aot_emit_task_wrappers(&a);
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
    a.volatile_locals = aot_has_try(&a, program);
    aot_plan_strbufs(&a, program);
    fprintf(out, "int main(void) {\n    aot_arena_init();\n");
    bool ok = true;
    for (uint32_t i = 0; i < prog->as.program.decls.count && ok; i++) {
        NodeId id = ast->extra[prog->as.program.decls.start + i];
        AstNode *n = &ast->nodes[id];
        if (n->kind == N_FUNC || n->kind == N_CLASS || n->kind == N_ENUM ||
            n->kind == N_INTERFACE || n->kind == N_EXTERN ||
            n->kind == N_NATIVE) continue;
        if (n->kind == N_USE) {
            aot_error(&a, n->span, "declaration not supported by the AOT core");
            ok = false;
            break;
        }
        ok = aot_stmt(&a, id);
    }
    fprintf(out, "    aot_threads_join_all();\n    aot_arena_destroy();\n    return 0;\n}\n");
    if (ok) ok = aot_emit_lambdas(&a);
    free(a.syms);
    return ok && a.errors == 0;
}
