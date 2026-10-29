#include "expr.h"
#include "ast.h"
#include "parser.h"
#include "scanner.h"
#include "error.h"
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>


typedef enum {
    SYM_UNARY_MINUS,
    SYM_MUL_DIV,
    SYM_ADD_SUB,
    SYM_REL,
    SYM_EQ,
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
    {SH,SH,SH,SH,ER,SH,SH,RD,RD},   //EQ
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

static PrecSymbol token_to_prec_symbol(TokenType type)
{
    switch(type)
    {
        case T_IDENT: return SYM_ID;
        case T_INT: return SYM_ID;
        case T_DOUBLE: return SYM_ID;
        case T_STRING: return SYM_ID;
        case KW_TRUE: return SYM_ID;
        case KW_FALSE: return SYM_ID;

        case T_PLUS: return SYM_ADD_SUB;
        case T_MINUS: return SYM_ADD_SUB;

        case T_MUL: return SYM_MUL_DIV;
        case T_DIV: return SYM_MUL_DIV;

        case T_LESS: return SYM_REL;
        case T_LESS_EQ: return SYM_REL;
        case T_GREATER: return SYM_REL;
        case T_GREATER_EQ: return SYM_REL;

        case T_EQ: return SYM_EQ;
        case T_NOT_EQ: return SYM_EQ;

        case T_LPAREN: return SYM_LPAREN;
        case T_RPAREN: return SYM_RPAREN;

        default: return SYM_END;
    }
}

int parse_expression(Scanner *scanner)//repair after getting AST
{
    StackNode *stack = NULL;
    stack_push(&stack, SYM_END);

    Token current_token;
    if(get_token(scanner, &current_token) != ERR_OK) {
        fprintf(stderr, "Error getting token in prec analysis\n");
        return NULL;
    }

    while(1)
    {
        PrecSymbol top_term = get_top_terminal(stack);
        PrecSymbol input_sym = token_to_prec_symbol(current_token.type);

        char relation = prec_table[top_term][input_sym];
        if (relation == '<'){
            /*code for shift*/
        } else if (relation == '>'){
            /* code for reduction */
        } else if (relation == '='){

        } else{
            //CHYBA
            return NULL;
        }
        

        if(top_term == SYM_END && input_sym == SYM_END)
        {
            break;
        }
    }

    //return ast(stack);
}