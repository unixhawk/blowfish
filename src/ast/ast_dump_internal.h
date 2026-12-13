#ifndef BLOW_AST_DUMP_INTERNAL_H
#define BLOW_AST_DUMP_INTERNAL_H

#include <stdio.h>

#include "ast.h"

void dump_node(const Ast *ast, NodeId id, int depth, FILE *out);
void dump_children(const Ast *ast, IdRange r, int depth, FILE *out);
void dump_str(const Ast *ast, StrId id, FILE *out);
void dump_type(const Ast *ast, TypeId id, FILE *out);

void dump_decl(const Ast *ast, NodeId id, int depth, FILE *out);
void dump_class_decl(const Ast *ast, NodeId id, int depth, FILE *out);
void dump_stmt(const Ast *ast, NodeId id, int depth, FILE *out);
void dump_expr(const Ast *ast, NodeId id, int depth, FILE *out);
void dump_type_node(const Ast *ast, NodeId id, int depth, FILE *out);

#endif /* BLOW_AST_DUMP_INTERNAL_H */
