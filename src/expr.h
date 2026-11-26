/*
 * Autor: Jan Cejka (xcejkaj00)
 */

#ifndef IFJ26_EXPR_H
#define IFJ26_EXPR_H

#include "ast.h"
#include "error.h"
#include "scanner.h"

AstNode *parse_expression(
    Scanner *input, Token *token,
    ErrorCode *err); // funkcia na spracovanie vyrazov (napr. if vyraz then...)

#endif
