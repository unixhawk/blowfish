#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "native_bridge.h"
#include "native_emit.h"
static bool gen_one(const Ast *ast, AstNode *e, NBuf *b, char *err,
                    size_t errlen) {
    char nb[128];
    if (!nname_of(ast, e->as.extern_.name, nb, sizeof(nb))) {
        snprintf(err, errlen, "extern: invalid native symbol name");
        return false;
    }
    NumKind rk = NK_VOID;
    const char *rc = "void";
    if (e->as.extern_.has_ret &&
        !ntype_info(ast, e->as.extern_.ret, &rk, &rc)) {
        snprintf(err, errlen, "extern `%s`: unsupported return type", nb);
        return false;
    }
    uint8_t ret_elem = 0;
    if (rk == NK_SLICE && !ntype_slice_elem(ast, e->as.extern_.ret, &ret_elem)) {
        snprintf(err, errlen, "extern `%s`: slice/ptr returns need a numeric element", nb);
        return false;
    }
    nbuff_addf(b, "extern %s %s(", rc, nb);
    if (e->as.extern_.params.count == 0) nbuff_addf(b, "void");
    for (uint32_t i = 0; i < e->as.extern_.params.count; i++) {
        NodeId pid = ast->extra[e->as.extern_.params.start + i];
        AstNode *p = &ast->nodes[pid];
        NumKind k;
        const char *c;
        if (!ntype_info(ast, p->as.param.type, &k, &c)) {
            snprintf(err, errlen, "extern `%s`: unsupported parameter type",
                     nb);
            return false;
        }
        nbuff_addf(b, "%s%s", i ? ", " : "", c);
    }
    nbuff_addf(b, ");\n");
    nbuff_addf(b, "static int blow_wrap_%s(const BlowValue *a, uint32_t "
                  "argc, BlowValue *r, void *user) {\n    (void)user;\n"
                  "    if (argc != %u) return 6;\n", nb,
               e->as.extern_.params.count);
    for (uint32_t i = 0; i < e->as.extern_.params.count; i++) {
        nbuff_addf(b, "    if (a[%u].kind == BLOW_VAL_NIL) return 6;\n", i);
    }
    if (rk == NK_VOID) nbuff_addf(b, "    %s(", nb);
    else nbuff_addf(b, "    %s v = %s(", rc, nb);
    for (uint32_t i = 0; i < e->as.extern_.params.count; i++) {
        NodeId pid = ast->extra[e->as.extern_.params.start + i];
        AstNode *p = &ast->nodes[pid];
        NumKind k;
        const char *c;
        ntype_info(ast, p->as.param.type, &k, &c);
        narg_expr(b, k, c, i);
    }
    nbuff_addf(b, ");\n");
    if (rk == NK_INT) {
        nbuff_addf(b, "    r->kind = BLOW_VAL_INT; r->as.i = (int64_t)v;\n");
    } else if (rk == NK_BOOL) {
        nbuff_addf(b, "    r->kind = BLOW_VAL_BOOL; r->as.b = v ? 1 : 0;\n");
    } else if (rk == NK_FLOAT) {
        nbuff_addf(b, "    r->kind = BLOW_VAL_FLOAT; r->as.f = (double)v;\n");
    } else if (rk == NK_STR) {
        nbuff_addf(b, "    if (v) { r->kind = BLOW_VAL_STRING;\n"
                      "        r->as.str.data = v;\n"
                      "        r->as.str.len = (uint32_t)strlen(v);\n"
                      "    } else { r->kind = BLOW_VAL_NIL; r->as.i = 0; }\n");
    } else if (rk == NK_SLICE) {
        /* The VM copies this while the call is live, so a static, heap or
         * caller-owned buffer is safe and a `ptr u8` surfaces as a slice. */
        nbuff_addf(b, "    r->kind = BLOW_VAL_SLICE;\n"
                      "    r->as.slice.data = v.data; r->as.slice.len = v.len;\n"
                      "    r->as.slice.perms = v.perms;\n");
    } else {
        nbuff_addf(b, "    r->kind = BLOW_VAL_NIL; r->as.i = 0;\n");
    }
    nbuff_addf(b, "    return 0;\n}\n\n");
    return true;
}
static const char *find_line(const char *text, const char *needle) {
    const char *p = text;
    while (p && *p) {
        const char *nl = strchr(p, '\n');
        const char *stop = nl ? nl : p + strlen(p);
        const char *hit = strstr(p, needle);
        if (hit && hit < stop) return p;
        p = nl ? nl + 1 : NULL;
    }
    return NULL;
}

bool cli_native_diag(const Ast *ast, NodeId program, DiagList *diags,
                     const char *output) {
    bool sig = strstr(output, "conflicting types") ||
               strstr(output, "conflicting declaration") ||
               strstr(output, "incompatible");
    bool miss = strstr(output, "undefined reference") ||
                strstr(output, "undefined symbol");
    if (!sig && !miss) return false;
    const char *code = sig ? "E0903" : "E0902";
    const char *needle = sig ? "conflicting" : "undefined";
    AstNode *prog = &ast->nodes[program];
    AstNode *first = NULL;
    for (uint32_t i = 0; i < prog->as.program.decls.count; i++) {
        NodeId id = ast->extra[prog->as.program.decls.start + i];
        AstNode *n = &ast->nodes[id];
        if (n->kind != N_EXTERN) {
            continue;
        }
        if (!first) first = n;
        char nb[128];
        if (!nname_of(ast, n->as.extern_.name, nb, sizeof(nb))) {
            continue;
        }
        if (!strstr(output, nb)) continue;
        BlowDiagnostic *d = diag_add(diags, BLOW_SEV_ERROR, code, n->span);
        snprintf(d->message, sizeof(d->message),
                 sig ? "native signature mismatch for `%s`"
                     : "unresolved native symbol `%s`", nb);
        const char *line = find_line(output, needle);
        d->has_help = line != NULL;
        if (line) snprintf(d->help, sizeof(d->help), "%s", line);
        return true;
    }
    if (first) {
        BlowDiagnostic *d = diag_add(diags, BLOW_SEV_ERROR, code, first->span);
        snprintf(d->message, sizeof(d->message),
                 sig ? "native signature mismatch" : "unresolved native symbol");
        return true;
    }
    return false;
}

bool cli_bridge_generate(const Ast *ast, NodeId program,
                         const char *native_include, char **out,
                         size_t *out_len, char *err, size_t errlen) {
    NBuf b;
    memset(&b, 0, sizeof(b));
    nbuff_addf(&b,
               "#include <stdint.h>\n#include <stdbool.h>\n#include <stddef.h>\n"
               "#include <string.h>\n"
               "/* Slice results are copied by the VM during the call. */\n"
               "#define BLOW_PERM_READ 1u\n#define BLOW_PERM_WRITE 2u\n"
               "#define BLOW_PERM_DEVICE 4u\n"
               "typedef enum { BLOW_VAL_NIL = 0, BLOW_VAL_BOOL,\n"
               "    BLOW_VAL_INT, BLOW_VAL_FLOAT, BLOW_VAL_STRING,\n"
               "    BLOW_VAL_SLICE } BlowValueKind;\n"
               "typedef struct { uint8_t *data; uint32_t len;\n"
               "    uint32_t perms; } BlowSlice;\n"
               "typedef struct { BlowValueKind kind; union { int b;\n"
               "    int64_t i; double f; struct { const char *data;\n"
               "    uint32_t len; } str; BlowSlice slice; } as; } BlowValue;\n"
               "typedef int (*BlowNativeFn)(const BlowValue *, uint32_t,\n"
               "    BlowValue *, void *);\n"
               "typedef struct { const char *name; uint32_t arity;\n"
               "    uint32_t ret_elem; BlowNativeFn fn; } BlowNativeEntry;\n\n");
    if (native_include && *native_include) {
        /* Header names do not process escapes; a double quote or newline
         * cannot be represented in #include "..." so reject it early. */
        if (strpbrk(native_include, "\"\n\r")) {
            snprintf(err, errlen,
                     "native source file name contains an unsupported quote "
                     "or newline");
            free(b.s);
            return false;
        }
        nbuff_addf(&b, "#include \"%s\"\n\n", native_include);
    }
    AstNode *prog = &ast->nodes[program];
    for (uint32_t i = 0; i < prog->as.program.decls.count; i++) {
        NodeId id = ast->extra[prog->as.program.decls.start + i];
        AstNode *n = &ast->nodes[id];
        if (n->kind == N_EXTERN && !gen_one(ast, n, &b, err, errlen)) {
            free(b.s);
            return false;
        }
    }
    nbuff_addf(&b, "uint32_t blow_native_abi(void) { return 3; }\n\n");
    nbuff_addf(&b, "static BlowNativeEntry blow_entries[] = {\n");
    for (uint32_t i = 0; i < prog->as.program.decls.count; i++) {
        NodeId id = ast->extra[prog->as.program.decls.start + i];
        AstNode *n = &ast->nodes[id];
        char nb[128];
        if (n->kind != N_EXTERN) continue;
        if (!nname_of(ast, n->as.extern_.name, nb, sizeof(nb))) continue;
        uint8_t re = 0;
        if (n->as.extern_.has_ret) (void)ntype_slice_elem(ast, n->as.extern_.ret, &re);
        nbuff_addf(&b, "    {\"%s\", %u, %u, blow_wrap_%s},\n", nb, n->as.extern_.params.count, re, nb);
    }
    nbuff_addf(&b, "    {0, 0, 0, 0}\n};\n"
                    "BlowNativeEntry *blow_native_table(void) {\n"
                    "    return blow_entries;\n}\n");

    if (!b.s) { snprintf(err, errlen, "out of memory"); return false; }
    *out = b.s;
    *out_len = b.n;
    return true;
}
