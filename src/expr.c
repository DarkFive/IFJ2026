#include "expr.h"
#include "ast.h"
#include "scanner.h"
#include "error.h"
#include <stdio.h>
#include <stdlib.h>


typedef enum {
    SYM_UNARY_MINUS,//TODO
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

typedef struct StackNode{
    PrecSymbol symbol;    
    TokenType token_type;
    AstNode *ast_node;
    struct StackNode *next;    
} StackNode;

static void stack_push(StackNode **top,PrecSymbol symbol,TokenType token_type,AstNode *node)
{
    StackNode *new_node = malloc(sizeof(StackNode));
    if(new_node == NULL) {
        fprintf(stderr, "Memory allocation failed\n");
        exit(EXIT_FAILURE);
    }
    new_node->symbol = symbol;
    new_node->token_type = token_type;
    new_node->ast_node = node;
    new_node->next = *top;
    *top = new_node;
}

static StackNode *stack_pop(StackNode **top)
{
    if(*top == NULL) {
        fprintf(stderr, "Stack underflow\n");
        exit(EXIT_FAILURE);
    }
    StackNode *temp = *top;
    *top = (*top)->next;
    return temp;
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

static AstNode *create_leaf_node(Token *token)
{
    AstNode *node = NULL;

    switch (token->type)
    {
        case T_INT:
            node = ast_new(NODE_INT_LITERAL,token->line);
            if(node != NULL)
            {
                node->as.int_value = token->int_value;
            }
            break;
        case T_DOUBLE:
            node = ast_new(NODE_DOUBLE_LITERAL,token->line);
            if(node != NULL)
            {
                node->as.double_value = token->double_value;
            }
            break;
        case T_STRING:
            node = ast_new(NODE_STRING_LITERAL,token->line);
            if (node != NULL)
            {
                node->as.string_value = token->str;
            }
            break;
        case T_IDENT:
            node = ast_new(NODE_IDENT, token->line);
            if (node != NULL)
            {
                node->as.ident = token->str;
            }
            break;
        case KW_TRUE:
            node = ast_new(NODE_INT_LITERAL,token->line);
            if (node != NULL)
            {
                node->as.int_value = 1;
            }
            break;
        case KW_FALSE:
            node = ast_new(NODE_INT_LITERAL,token->line);
            if (node != NULL)
            {
                node->as.int_value = 0;
            }
            break;
        default:
            break;
    }

    return node;
}

AstNode *parse_expression(Scanner *input,ErrorCode *err)
{
    StackNode *stack = NULL;
    stack_push(&stack, SYM_END,0,NULL);

    Token current_token;
    if(get_token(input, &current_token) != ERR_OK) {
        *err = ERR_INTERNAL;
        return NULL;
    }

    while(1)
    {
        PrecSymbol top_term = get_top_terminal(stack);
        PrecSymbol input_sym = token_to_prec_symbol(current_token.type);

        if(top_term == SYM_END && input_sym == SYM_END)
        {
            if (stack->next != NULL && stack->next->symbol == SYM_EXPR && stack->next->next != NULL && stack->next->next->symbol == SYM_END)
            {
                AstNode *final_ast = stack->next->ast_node;
                return final_ast;
            }
            break;
        }

        char rule = prec_table[top_term][input_sym];
        if (rule == '<' || rule == '=')
        {
            AstNode *leaf = NULL;
            if (input_sym == SYM_ID)
            {
                leaf = create_leaf_node(&current_token);
            }
            stack_push(&stack,input_sym,current_token.type,leaf);

            if(get_token(input, &current_token) != ERR_OK) {
                *err = ERR_INTERNAL;
                return NULL;
            }                
        }else if (rule == '>')
        {
            if (top_term == SYM_RPAREN) //grammar E::(E)
            {
                StackNode *rparen = stack_pop(&stack);
                StackNode *expr = stack_pop(&stack);
                StackNode *lparen = stack_pop(&stack);

                AstNode *inner_ast = expr->ast_node;

                free(rparen);
                free(expr);
                free(lparen);

                stack_push(&stack,SYM_EXPR,0,inner_ast);
            }else if (top_term == SYM_ID) //grammar E::i
            {
                StackNode *literal = stack_pop(&stack);

                AstNode *leaf_ast = literal->ast_node;
                free(literal);

                stack_push(&stack,SYM_EXPR,0,leaf_ast);
            }else{ //grammar E::E op E

                StackNode *right = stack_pop(&stack);
                StackNode *op = stack_pop(&stack);
                StackNode *left = stack_pop(&stack);

                AstBinaryOp bin_op;

                if (op->symbol == SYM_ADD_SUB)
                {
                    if (op->token_type == T_PLUS)
                    {
                        bin_op = BIN_ADD;
                    }else{
                        bin_op = BIN_SUB;
                    }                    
                }else if (op->symbol == SYM_MUL_DIV)
                {
                    if (op->token_type  == T_MUL)
                    {
                        bin_op = BIN_MUL;
                    }else{
                        bin_op = BIN_DIV;
                    }                    
                }else if (op->symbol == SYM_REL)
                {
                    if (op->token_type  == T_LESS)
                    {
                        bin_op = BIN_LT;
                    }else if (op->token_type  == T_LESS_EQ)
                    {
                        bin_op = BIN_LE;
                    }else if (op->token_type  == T_GREATER)
                    {
                        bin_op = BIN_GT;
                    }else{
                        bin_op = BIN_GE;
                    }                                                            
                }
                
                AstNode *new_ast = ast_new(NODE_BIN_OPERATION,0);
                new_ast->as.binary.op = bin_op;
                new_ast->as.binary.left = left->ast_node;
                new_ast->as.binary.right = right->ast_node;

                free(right);
                free(op);
                free(left);

                stack_push(&stack,SYM_EXPR,0,new_ast);
            }                                    
        }                                   
    }
    
    return NULL; 
}