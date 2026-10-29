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
    SYM_END,
    SYM_EXPR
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

typedef struct {
    PrecSymbol symbol;
    //ASTNode *ast_node;
    struct StackNode *next;
} StackNode;

static void stack_push(StackNode **top,PrecSymbol symbol/*,ASTNode *node */)
{
    StackNode *new_node = malloc(sizeof(StackNode));
    if(new_node == NULL) {
        fprintf(stderr, "Memory allocation failed\n");
        exit(EXIT_FAILURE);
    }
    new_node->symbol = symbol;
    //new_node->ast_node = node;
    new_node->next = *top;
    *top = new_node;
}

static void stack_pop(StackNode **top)
{
    if(*top == NULL) {
        fprintf(stderr, "Stack underflow\n");
        exit(EXIT_FAILURE);
    }
    StackNode *temp = *top;
    *top = (*top)->next;
    free(temp);
}

static PrecSymbol get_top_terminal(StackNode *top)
{
    StackNode *current = top;
    while(current)
    {
        if(current->symbol != SYM_EXPR)
        {
            return current->symbol;
        }
        current = current->next;
    }
    return SYM_END; // Return SYM_END if no terminal is found
}

void parse_expression()
{
    
}