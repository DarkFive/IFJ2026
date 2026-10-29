#include "expr.h"
#include "ast.h"
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>


typedef enum {
    SYM_UNARY_MINUS,
    SYM_MUL_DIV,
    SYM_ADD_SUB,
    SYM_REL,
    SYM_EQUIV,
    SYM_ID,
    SYM_LPAREN,
    SYM_RPAREN,
    SYM_END
} PrecSymbol;

#define SH '<'
#define RD '>'
#define EQ '='
#define ER ' '

static const char prec_table[9][9] = {
    {SH,RD,RD,RD,RD,SH,SH,ER,RD},   //UNARY_MINUS
    {SH,RD,RD,RD,RD,SH,SH,RD,RD},   //MUL_DIV
    {SH,SH,RD,RD,RD,SH,SH,RD,RD},   //ADD_SUB
    {SH,SH,SH,ER,RD,SH,SH,RD,RD},   //REL
    {SH,SH,SH,SH,ER,SH,SH,RD,RD},   //EQUIV
    {ER,RD,RD,RD,RD,ER,ER,RD,RD},   //ID
    {SH,SH,SH,SH,SH,SH,SH,EQ,ER},   //LPAREN
    {ER,RD,RD,RD,RD,ER,ER,RD,RD},   //RPAREN
    {SH,SH,SH,SH,SH,SH,SH,ER,ER}    //END
};
