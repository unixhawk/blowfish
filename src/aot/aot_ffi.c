#include <stdio.h>
#include <string.h>

#include "aot.h"

static bool type_name(Aot *a, TypeId t, char *buf, size_t cap) {
    if (t == BLOW_NONE || t >= a->ast->node_count) return false;
    AstNode *n = &a->ast->nodes[t];
    if (n->kind != N_TYPE_BASE) return false;
    uint32_t len = 0;
    const char *s = ast_str(a->ast, n->as.type.name, &len);
    if (len >= cap) return false;
    memcpy(buf, s, len);
    buf[len] = '\0';
    return true;
}

const char *aot_ffi_ctype(Aot *a, TypeId t) {
    char s[32];
    if (!type_name(a, t, s, sizeof(s))) return NULL;
    if (!strcmp(s, "i8")) return "int8_t";
    if (!strcmp(s, "i16")) return "int16_t";
    if (!strcmp(s, "i32")) return "int32_t";
    if (!strcmp(s, "i64")) return "int64_t";
    if (!strcmp(s, "u8")) return "uint8_t";
    if (!strcmp(s, "u16")) return "uint16_t";
    if (!strcmp(s, "u32")) return "uint32_t";
    if (!strcmp(s, "u64")) return "uint64_t";
    if (!strcmp(s, "usize")) return "size_t";
    if (!strcmp(s, "f32")) return "float";
    if (!strcmp(s, "f64")) return "double";
    if (!strcmp(s, "bool")) return "bool";
    if (!strcmp(s, "string")) return "const char *";
    return NULL;
}

AotExtern *aot_find_extern(Aot *a, StrId name) {
    for (uint32_t i = 0; i < a->nexterns; i++) {
        if (a->externs[i].name == name) return &a->externs[i];
    }
    return NULL;
}

bool aot_collect_ffi(Aot *a, NodeId program) {
    AstNode *prog = &a->ast->nodes[program];
    for (uint32_t i = 0; i < prog->as.program.decls.count; i++) {
        NodeId id = a->ast->extra[prog->as.program.decls.start + i];
        AstNode *n = &a->ast->nodes[id];
        if (n->kind != N_EXTERN) continue;
        if (a->nexterns == 32 || n->as.extern_.params.count > AOT_MAX_PARAM) {
            aot_error(a, n->span, "extern is too large for the AOT core");
            return false;
        }
        AotExtern *ex = &a->externs[a->nexterns];
        memset(ex, 0, sizeof(*ex));
        ex->name = n->as.extern_.name;
        ex->has_ret = n->as.extern_.has_ret;
        ex->ret = n->as.extern_.ret;
        if (ex->has_ret && !aot_ffi_ctype(a, ex->ret)) {
            aot_error(a, n->span, "unsupported extern return type");
            return false;
        }
        ex->nparams = n->as.extern_.params.count;
        for (uint32_t p = 0; p < ex->nparams; p++) {
            NodeId pid = a->ast->extra[n->as.extern_.params.start + p];
            AstNode *par = &a->ast->nodes[pid];
            if (!aot_ffi_ctype(a, par->as.param.type)) {
                aot_error(a, par->span, "unsupported extern parameter type");
                return false;
            }
            ex->ptype[p] = par->as.param.type;
        }
        a->nexterns++;
    }
    return true;
}

void aot_emit_ffi_protos(Aot *a) {
    for (uint32_t i = 0; i < a->nexterns; i++) {
        AotExtern *ex = &a->externs[i];
        uint32_t len = 0;
        const char *name = ast_str(a->ast, ex->name, &len);
        fprintf(a->out, "extern %s %.*s(",
                ex->has_ret ? aot_ffi_ctype(a, ex->ret) : "void",
                (int)len, name);
        for (uint32_t p = 0; p < ex->nparams; p++) {
            fprintf(a->out, "%s%s", p ? ", " : "",
                    aot_ffi_ctype(a, ex->ptype[p]));
        }
        fputs(");\n", a->out);
    }
}

void aot_emit_native(Aot *a, NodeId program) {
    AstNode *prog = &a->ast->nodes[program];
    for (uint32_t i = 0; i < prog->as.program.decls.count; i++) {
        NodeId id = a->ast->extra[prog->as.program.decls.start + i];
        AstNode *n = &a->ast->nodes[id];
        if (n->kind != N_NATIVE) continue;
        uint32_t len = 0;
        const char *text = ast_str(a->ast, n->as.native_.text, &len);
        fwrite(text, 1, len, a->out);
        fputc('\n', a->out);
    }
}

AotType aot_extern_type(Aot *a, AstNode *call, bool *handled) {
    *handled = false;
    AstNode *callee = &a->ast->nodes[call->as.call.callee];
    if (callee->kind != N_IDENT) return AOT_BAD;
    AotExtern *ex = aot_find_extern(a, callee->as.ident.name);
    if (!ex) return AOT_BAD;
    *handled = true;
    return ex->has_ret ? aot_type(a, ex->ret) : AOT_VOID;
}

bool aot_extern_call(Aot *a, AstNode *call, AotType *type, bool *handled) {
    *handled = false;
    AstNode *callee = &a->ast->nodes[call->as.call.callee];
    if (callee->kind != N_IDENT) return true;
    AotExtern *ex = aot_find_extern(a, callee->as.ident.name);
    if (!ex) return true;
    *handled = true;
    if (call->as.call.args.count != ex->nparams) {
        aot_error(a, call->span, "extern argument count mismatch");
        return false;
    }
    uint32_t len = 0;
    const char *name = ast_str(a->ast, ex->name, &len);
    fprintf(a->out, "%.*s(", (int)len, name);
    for (uint32_t i = 0; i < ex->nparams; i++) {
        NodeId aid = a->ast->extra[call->as.call.args.start + i];
        NodeId eid = a->ast->nodes[aid].as.arg.value;
        AotType at;
        if (i) fputs(", ", a->out);
        if (!aot_expr(a, eid, &at)) return false;
    }
    fputc(')', a->out);
    *type = ex->has_ret ? aot_type(a, ex->ret) : AOT_VOID;
    return true;
}
