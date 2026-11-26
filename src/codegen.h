/*
 * Autor: Jan Cejka (xcejkaj00)
 */

#ifndef IFJ26_CODEGEN_H
#define IFJ26_CODEGEN_H
#include "ast.h"
#include "error.h"

ErrorCode Codegen_expr(AstNode *node);
ErrorCode gen_stmt(AstNode *node);
ErrorCode Codegen(AstNode *program_ast);
#endif
