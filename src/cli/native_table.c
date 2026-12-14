#include <stdio.h>
#include <string.h>

#include "native_emit.h"
#include "native_table.h"
#include "slice_elem.h"

static bool class_size(Program *p, const char *name, uint32_t len,
                       uint32_t *size) {
    for (uint32_t i = 0; i < p->field_count; i++) {
        FieldDesc *f = &p->fields[i];
        uint32_t cl = 0;
        const char *cn = program_name(p, f->class_name, &cl);
        if (cl == len && memcmp(cn, name, len) == 0) {
            if (!f->class_size) return false;
            *size = f->class_size;
            return true;
        }
    }
    return false;
}

static bool ret_meta(const Ast *ast, Program *prog, AstNode *e, uint8_t *elem,
                     uint32_t *size, const char **cls, uint32_t *clen) {
    *elem = 0; *size = 0; *cls = NULL; *clen = 0;
    if (!e->as.extern_.has_ret) return true;
    TypeId t = e->as.extern_.ret;
    NumKind k;
    const char *c;
    if (!ntype_info(ast, t, &k, &c)) return false;
    if (k != NK_SLICE) return true;
    if (ntype_slice_elem(ast, t, elem)) {
        *size = slice_elem_width(*elem);
        return true;
    }
    AstNode *n = &ast->nodes[t];
    TypeId inner = n->as.type.inner;
    if (inner == BLOW_NONE || inner >= ast->node_count) return false;
    AstNode *in = &ast->nodes[inner];
    if (in->kind != N_TYPE_BASE) return false;
    *cls = ast_str(ast, in->as.type.name, clen);
    if (*clen == 6 && memcmp(*cls, "string", 6) == 0) {
        *elem = 254;
        *size = (uint32_t)sizeof(char *);
        *cls = NULL;
        *clen = 0;
        return true;
    }
    if (!class_size(prog, *cls, *clen, size)) return false;
    *elem = 255;
    return true;
}

bool cli_native_table(NBuf *b, const Ast *ast, NodeId program,
                      Program *prog, char *err, size_t errlen) {
    nbuff_addf(b, "static BlowNativeEntry blow_entries[] = {\n");
    for (uint32_t i = 0; i < ast->nodes[program].as.program.decls.count; i++) {
        NodeId id = ast->extra[ast->nodes[program].as.program.decls.start + i];
        AstNode *n = &ast->nodes[id];
        if (n->kind != N_EXTERN) continue;
        char nb[128];
        if (!nname_of(ast, n->as.extern_.name, nb, sizeof(nb))) continue;
        uint8_t re = 0;
        uint32_t rs = 0, clen = 0;
        const char *rc = NULL;
        if (!ret_meta(ast, prog, n, &re, &rs, &rc, &clen)) {
            snprintf(err, errlen, "extern `%s`: slice element is not fixed-layout", nb);
            return false;
        }
        char cls_lit[144] = "0";
        if (rc) {
            cls_lit[0] = '"';
            memcpy(cls_lit + 1, rc, clen);
            cls_lit[clen + 1] = '"';
            cls_lit[clen + 2] = '\0';
        }
        nbuff_addf(b, "    {\"%s\", %u, %u, %u, %s, blow_wrap_%s},\n",
                   nb, n->as.extern_.params.count, re, rs, cls_lit, nb);
    }
    nbuff_addf(b, "    {0, 0, 0, 0, 0, 0}\n};\n"
                  "BlowNativeEntry *blow_native_table(void) {\n"
                  "    return blow_entries;\n}\n");
    return true;
}
