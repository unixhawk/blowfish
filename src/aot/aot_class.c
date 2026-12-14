#include <stdio.h>
#include <string.h>

#include "aot.h"

const char *aot_ctype(Aot *a, AotType t) {
    if (aot_is_map(t)) return "AotMap *";
    if (aot_is_func(t)) return "AotFn";
    if (aot_is_class(t)) {
        AotClass *c = aot_class(a, t);
        return c ? c->cname : "int64_t";
    }
    if (aot_is_enum(t)) return aot_is_payload_enum(a, t) ? "AotEnumVal" : "int64_t";
    if (aot_is_iface(t)) return "AotIfaceVal";
    if (aot_is_thread(t)) return "AotThread *";
    if (aot_is_task(t)) return "AotTask *";
    switch (t) {
    case AOT_INT: return "int64_t";
    case AOT_BOOL: return "bool";
    case AOT_FLOAT: return "double";
    case AOT_STRING: return "const char *";
    case AOT_VOID: return "void";
    case AOT_DYN: return "AotDyn";
    case AOT_SELECT: return "AotSelect"; case AOT_NIL: return "void";
    case AOT_CHAN: return "AotChan *";
    case AOT_SHARED: return "AotShared *";
    case AOT_LIST_INT: case AOT_LIST_FLOAT:
    case AOT_LIST_BOOL: case AOT_LIST_STRING: return "AotList *";

    case AOT_ATOM_INT: return "AotAtomI64 *";
    case AOT_ATOM_FLOAT: return "AotAtomF64 *";
    case AOT_ATOM_BOOL: return "AotAtomBool *";
    default: return "int64_t";
    }
}

bool aot_is_list(AotType t) {
    return (int)t >= AOT_LIST_INT && (int)t <= AOT_LIST_STRING;
}

AotType aot_list_elem(AotType t) {
    switch (t) {
    case AOT_LIST_INT: return AOT_INT;
    case AOT_LIST_FLOAT: return AOT_FLOAT;
    case AOT_LIST_BOOL: return AOT_BOOL;
    case AOT_LIST_STRING: return AOT_STRING;
    default: return AOT_BAD;
    }
}
AotType aot_list_of(AotType elem) {
    switch (elem) {
    case AOT_INT: return AOT_LIST_INT;
    case AOT_FLOAT: return AOT_LIST_FLOAT;
    case AOT_BOOL: return AOT_LIST_BOOL;
    case AOT_STRING: return AOT_LIST_STRING;
    default: return AOT_BAD;
    }
}
bool aot_is_class(AotType t) {
    return (int)t >= AOT_CLASS_BASE && (int)t < AOT_ENUM_BASE;
}
AotClass *aot_class(Aot *a, AotType t) {
    int i = (int)t - AOT_CLASS_BASE;
    return (i >= 0 && (uint32_t)i < a->nclasses) ? &a->classes[i] : NULL;
}
AotClass *aot_find_class(Aot *a, StrId name) {
    for (uint32_t i = 0; i < a->nclasses; i++) {
        if (a->classes[i].name == name) return &a->classes[i];
    }
    return NULL;
}
int aot_find_field(AotClass *c, StrId name) {
    for (uint32_t i = 0; i < c->nfields; i++) {
        if (c->fname[i] == name) return (int)i;
    }
    return -1;
}
static AotType class_type(Aot *a, AotClass *c) {
    return (AotType)(AOT_CLASS_BASE + (int)(c - a->classes));
}
bool aot_collect_classes(Aot *a, NodeId program) {
    AstNode *prog = &a->ast->nodes[program];
    for (uint32_t i = 0; i < prog->as.program.decls.count; i++) {
        NodeId id = a->ast->extra[prog->as.program.decls.start + i];
        AstNode *n = &a->ast->nodes[id];
        if (n->kind != N_CLASS) continue;
        if (a->nclasses == AOT_MAX_CLASS) {
            aot_error(a, n->span, "too many classes for the AOT core");
            return false;
        }
        AotClass *c = &a->classes[a->nclasses];
        memset(c, 0, sizeof(*c));
        c->node = id;
        c->name = n->as.class_.name;
        snprintf(c->cname, sizeof(c->cname), "cls%u", a->nclasses);
        a->nclasses++;
    }
    for (uint32_t ci = 0; ci < a->nclasses; ci++) {
        AotClass *c = &a->classes[ci];
        AstNode *n = &a->ast->nodes[c->node];
        if (n->as.class_.fields.count > AOT_MAX_FIELD) {
            aot_error(a, n->span, "class has too many fields for the AOT core");
            return false;
        }
        for (uint32_t i = 0; i < n->as.class_.fields.count; i++) {
            NodeId fid = a->ast->extra[n->as.class_.fields.start + i];
            AstNode *f = &a->ast->nodes[fid];
            AotType t = aot_type(a, f->as.field.type);
            if (t == AOT_BAD || aot_is_class(t) || aot_is_iface(t) ||
                aot_is_func(t) || t == AOT_VOID) {
                aot_error(a, f->span,
                          "AOT class fields must be primitive or string");
                return false;
            }
            c->fname[c->nfields] = f->as.field.name;
            snprintf(c->fcname[c->nfields], 8, "f%u", c->nfields);
            c->ftype[c->nfields] = t;
            c->nfields++;
        }
    }
    return true;
}
void aot_emit_structs(Aot *a) {
    for (uint32_t i = 0; i < a->nclasses; i++) {
        AotClass *c = &a->classes[i];
        fprintf(a->out, "typedef struct %s { ", c->cname);
        for (uint32_t k = 0; k < c->nfields; k++) {
            fprintf(a->out, "%s %s; ", aot_ctype(a, c->ftype[k]),
                    c->fcname[k]);
        }
        fprintf(a->out, "} %s;\n", c->cname);
    }
    fputc('\n', a->out);
}
bool aot_class_constructor(Aot *a, AstNode *call, AotType *type) {
    AstNode *cal = &a->ast->nodes[call->as.call.callee];
    AotClass *c = aot_find_class(a, cal->as.ident.name);
    if (!c) return false;
    uint32_t argc = call->as.call.args.count;
    if (argc > c->nfields) { aot_error(a, call->span, "too many constructor arguments"); return false; }
    fprintf(a->out, "((%s){ ", c->cname);
    for (uint32_t i = 0; i < argc; i++) {
        NodeId aid = a->ast->extra[call->as.call.args.start + i];
        AstNode *arg = &a->ast->nodes[aid];
        int fi = arg->as.arg.has_name ? aot_find_field(c, arg->as.arg.name)
                                      : (int)i;
        if (fi < 0 || (uint32_t)fi >= c->nfields) { aot_error(a, arg->span, "unknown class field"); return false; }
        fprintf(a->out, ".%s = ", c->fcname[fi]);
        AotType at;
        if (!aot_expr(a, arg->as.arg.value, &at)) return false;
        fputs(", ", a->out);
    }
    fputs(" })", a->out);
    *type = class_type(a, c);
    return true;
}
bool aot_class_field(Aot *a, AstNode *member, AotType *type) {
    bool ok = true;
    AotType ot = aot_infer(a, member->as.member.object, &ok);
    if (!ok || !aot_is_class(ot)) return false;
    AotClass *c = aot_class(a, ot);
    int fi = aot_find_field(c, member->as.member.name);
    if (fi < 0) { aot_error(a, member->span, "unknown class field"); return false; }
    AstNode *obj = &a->ast->nodes[member->as.member.object];
    if (obj->kind != N_IDENT) { aot_error(a, member->span, "AOT field access requires a local"); return false; }
    AotSym *s = aot_find(a, obj->as.ident.name);
    if (!s) return false;
    fprintf(a->out, "(%s%s%s)", s->cname, s->is_ptr ? "->" : ".",
            c->fcname[fi]);
    *type = c->ftype[fi];
    return true;
}
bool aot_class_field_set(Aot *a, AstNode *assign, bool *handled) {
    *handled = false;
    AstNode *t = &a->ast->nodes[assign->as.assign.target];
    if (t->kind != N_MEMBER) return true;
    *handled = true;
    bool ok = true;
    AotType ot = aot_infer(a, t->as.member.object, &ok);
    if (!ok || !aot_is_class(ot)) {
        aot_error(a, t->span, "field assignment requires a class value");
        return false;
    }
    AotClass *c = aot_class(a, ot);
    int fi = aot_find_field(c, t->as.member.name);
    AstNode *obj = &a->ast->nodes[t->as.member.object];
    if (fi < 0 || obj->kind != N_IDENT) {
        aot_error(a, t->span, "AOT field assignment requires a local");
        return false;
    }
    AotSym *s = aot_find(a, obj->as.ident.name);
    if (!s) return false;
    fprintf(a->out, "    %s%s%s = ", s->cname, s->is_ptr ? "->" : ".",
            c->fcname[fi]);
    AotType vt;
    if (!aot_expr(a, assign->as.assign.value, &vt)) return false;
    fputs(";\n", a->out);
    return true;
}
