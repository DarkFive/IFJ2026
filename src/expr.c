#include "expr.h"
#include "ast.h"
#include "scanner.h"
#include "error.h"
#include <stdio.h>
#include <stdlib.h>


typedef enum {
    SYM_UNARY_MINUS,
    SYM_NOT,
    SYM_MUL_DIV,
    SYM_ADD_SUB,
    SYM_REL,
    SYM_EQ,
    SYM_AND,
    SYM_OR,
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

static const char prec_table[12][12] = {
//   -  !  */ +- rel == && || id (  )  $
    {SH,SH,RD,RD,RD,RD,RD,RD,SH,SH,RD,RD},   //UNARY_MINUS
    {SH,SH,RD,RD,RD,RD,RD,RD,SH,SH,RD,RD},   //NOT
    {SH,SH,RD,RD,RD,RD,RD,RD,SH,SH,RD,RD},   //MUL_DIV
    {SH,SH,SH,RD,RD,RD,RD,RD,SH,SH,RD,RD},   //ADD_SUB
    {SH,SH,SH,SH,ER,RD,RD,RD,SH,SH,RD,RD},   //REL
    {SH,SH,SH,SH,SH,ER,RD,RD,SH,SH,RD,RD},   //EQ
    {SH,SH,SH,SH,SH,SH,RD,RD,SH,SH,RD,RD},   //AND
    {SH,SH,SH,SH,SH,SH,SH,RD,SH,SH,RD,RD},   //OR
    {ER,ER,RD,RD,RD,RD,RD,RD,ER,ER,RD,RD},   //ID
    {SH,SH,SH,SH,SH,SH,SH,SH,SH,SH,EQ,ER},   //LPAREN
    {ER,ER,RD,RD,RD,RD,RD,RD,ER,ER,RD,RD},   //RPAREN
    {SH,SH,SH,SH,SH,SH,SH,SH,SH,SH,ER,ER}    //END
};

typedef struct StackNode{
    PrecSymbol symbol;    
    TokenType token_type;
    AstNode *ast_node;
    int line;
    struct StackNode *next;
} StackNode;

static int stack_push(StackNode **top,PrecSymbol symbol,TokenType token_type,AstNode *node)
{
    StackNode *new_node = malloc(sizeof(StackNode));
    if(new_node == NULL) {
        return -1;        
    }
    new_node->symbol = symbol;
    new_node->token_type = token_type;
    new_node->ast_node = node;
    new_node->line = node != NULL ? node->line : 0;
    new_node->next = *top;
    *top = new_node;
    return 0; 
}

static StackNode *stack_pop(StackNode **top)
{
    if(*top == NULL) {
        return NULL;        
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
    return SYM_END; // ak sa nenajde ziadny terminal, vrati SYM_END
}

static PrecSymbol token_to_prec_symbol(TokenType type,StackNode *stack,int open_parens)
{
    if(type == T_RPAREN && open_parens == 0)
    {
        return SYM_END;
    }

    switch(type)
    {
        case T_IDENT: return SYM_ID;
        case T_INT: return SYM_ID;
        case T_DOUBLE: return SYM_ID;
        case T_STRING: return SYM_ID;
        case KW_TRUE: return SYM_ID;
        case KW_FALSE: return SYM_ID;

        case T_PLUS: return SYM_ADD_SUB;
        case T_MINUS: 
            if(stack != NULL && (stack->symbol == SYM_EXPR || stack->symbol == SYM_ID || stack->symbol == SYM_RPAREN))
            {
                return SYM_ADD_SUB;
            }else{
                return SYM_UNARY_MINUS; 
            }

        case T_MUL: return SYM_MUL_DIV;
        case T_DIV: return SYM_MUL_DIV;

        case T_LESS: return SYM_REL;
        case T_LESS_EQ: return SYM_REL;
        case T_GREATER: return SYM_REL;
        case T_GREATER_EQ: return SYM_REL;

        case T_EQ: return SYM_EQ;
        case T_NOT_EQ: return SYM_EQ;

        case T_NOT: return SYM_NOT;
        case T_AND: return SYM_AND;
        case T_OR: return SYM_OR;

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
            node = ast_new(NODE_BOOL_LITERAL,token->line);
            if (node != NULL)
            {
                node->as.int_value = 1;
            }
            break;
        case KW_FALSE:
            node = ast_new(NODE_BOOL_LITERAL,token->line);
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

static void stack_free(StackNode **top)
{
    while (*top != NULL)
    {
        StackNode *temp = *top;
        *top = (*top)->next;
        if(temp->ast_node != NULL)
        {
            ast_free(temp->ast_node);
        }
        free(temp);
    }
}

static ErrorCode parse_call_args(Scanner *input,Token *token,AstNode *call)
{
    ErrorCode err = get_token(input, token);
    if(err != ERR_OK) {
        return err;
    }
    if(token->type == T_RPAREN) {
        return get_token(input, token);
    }

    while(1)
    {
        AstNode *arg = parse_expression(input, token, &err);
        if(arg == NULL) {
            return err;
        }
        if(ast_list_push(&call->as.call.args, arg) != ERR_OK) {
            ast_free(arg);
            return ERR_INTERNAL;
        }

        if(token->type == T_COMMA) {
            err = get_token(input, token);
            if(err != ERR_OK) {
                return err;
            }
        }else if(token->type == T_RPAREN) {
            return get_token(input, token);
        }else{
            error_report(ERR_SYNTAX, token->line, "expected ',' or ')' in function call arguments");
            return ERR_SYNTAX;
        }
    }
}

static AstNode *parse_ident_or_call(Scanner *input,Token *token,ErrorCode *err)
{
    char *name = token->str;
    int line = token->line;
    token->str = NULL;

    *err = get_token(input, token);
    if(*err != ERR_OK) {
        free(name);
        return NULL;
    }

    if(token->type != T_LPAREN)
    {
        AstNode *ident = ast_new(NODE_IDENT, line);
        if(ident == NULL) {
            free(name);
            *err = ERR_INTERNAL;
            return NULL;
        }
        ident->as.ident = name;
        return ident;
    }

    AstNode *call = ast_new(NODE_FUNCTION_CALL, line);
    if(call == NULL) {
        free(name);
        *err = ERR_INTERNAL;
        return NULL;
    }
    call->as.call.name = name;

    *err = parse_call_args(input, token, call);
    if(*err != ERR_OK) {
        ast_free(call);
        return NULL;
    }
    return call;
}

AstNode *parse_expression(Scanner *input,Token *token,ErrorCode *err)
{
    *err = ERR_OK;
    StackNode *stack = NULL;
    if(stack_push(&stack,SYM_END,0,NULL) != 0) {
        *err = ERR_INTERNAL;
        stack_free(&stack);
        return NULL;
    }

    int open_parens = 0;

    while(1)
    {
        PrecSymbol top_term = get_top_terminal(stack);
        PrecSymbol input_sym = token_to_prec_symbol(token->type,stack,open_parens);

        if(top_term == SYM_END && input_sym == SYM_END)
        {
            if (stack != NULL && stack->symbol == SYM_EXPR && stack->next != NULL && stack->next->symbol == SYM_END)
            {
                AstNode *final_ast = stack->ast_node;
                StackNode *expr_node = stack_pop(&stack);
                StackNode *end_node = stack_pop(&stack);
                free(expr_node);
                free(end_node);
                return final_ast;
            }
            *err = ERR_SYNTAX;            
            break;
        }
        

        char rule = prec_table[top_term][input_sym];
        if (rule == '<' || rule == '=')
        {
            if (input_sym == SYM_ID && token->type == T_IDENT)
            {
                AstNode *leaf = parse_ident_or_call(input, token, err);
                if(leaf == NULL) {
                    break;
                }
                if(stack_push(&stack,SYM_ID,T_IDENT,leaf) != 0) {
                    ast_free(leaf);
                    *err = ERR_INTERNAL;
                    break;
                }
                continue;
            }

            AstNode *leaf = NULL;
            if (input_sym == SYM_ID)
            {
                leaf = create_leaf_node(token);
                if(leaf == NULL) {
                    *err = ERR_INTERNAL;
                    break;
                }
                token->str = NULL;
            }
            if(stack_push(&stack,input_sym,token->type,leaf) != 0) {
                ast_free(leaf);
                *err = ERR_INTERNAL;
                break;
            }
            stack->line = token->line;

            if(input_sym == SYM_LPAREN) {
                open_parens++;
            }else if(input_sym == SYM_RPAREN) {
                open_parens--;
            }

            ErrorCode token_err = get_token(input, token);
            if(token_err != ERR_OK) {
                *err = token_err;
                break;
            }
        }else if (rule == '>')        
        {
            if (top_term == SYM_RPAREN) //pravidlo E::(E)
            {
                StackNode *rparen = stack_pop(&stack);
                StackNode *second = stack_pop(&stack);

                if(rparen == NULL || second == NULL) {
                    *err = ERR_SYNTAX;
                    if(rparen != NULL){
                        ast_free(rparen->ast_node);
                        free(rparen);                        
                    }
                    if(second != NULL){
                        ast_free(second->ast_node);
                        free(second);                        
                    }
                    break;
                }

                if(second->symbol == SYM_LPAREN) //pripad E::()
                {
                    int unit_line = second->line;
                    free(rparen);
                    free(second);

                    AstNode *new_ast = ast_new(NODE_UNIT_LITERAL,unit_line);
                    if(new_ast == NULL) {
                        *err = ERR_INTERNAL;
                        break;
                    }

                    if(stack_push(&stack,SYM_EXPR,0,new_ast) != 0) {                        
                        ast_free(new_ast);                                                    
                        *err = ERR_INTERNAL;
                        break;
                    }
                }else{ //pripad E::(E)
                    StackNode *lparen = stack_pop(&stack);
                    if(lparen == NULL || lparen->symbol != SYM_LPAREN || second->symbol != SYM_EXPR) {
                        *err = ERR_SYNTAX;
                        ast_free(rparen->ast_node);
                        free(rparen);
                        ast_free(second->ast_node);
                        free(second);
                        if(lparen != NULL){
                            ast_free(lparen->ast_node);
                            free(lparen);                            
                        }
                        break;
                    }                    

                    AstNode *inner_ast = second->ast_node;
                    if(inner_ast == NULL) {
                        *err = ERR_INTERNAL;
                        free(rparen);
                        free(second);
                        free(lparen);
                        break;
                    }

                    free(rparen);
                    free(second);
                    free(lparen);

                    if(stack_push(&stack,SYM_EXPR,0,inner_ast) != 0) {
                        ast_free(inner_ast);
                        *err = ERR_INTERNAL;
                        break;
                    }
                }                                
            }else if (top_term == SYM_ID) //pravidlo E::i
            {
                StackNode *literal = stack_pop(&stack);
                if(literal == NULL) {
                    *err = ERR_INTERNAL;
                    break;
                }

                AstNode *leaf_ast = literal->ast_node;
                free(literal);

                if(stack_push(&stack,SYM_EXPR,0,leaf_ast) != 0) {
                    if(leaf_ast != NULL){
                        ast_free(leaf_ast);                        
                    }
                    *err = ERR_INTERNAL;
                    break;
                }
            }else if(top_term == SYM_UNARY_MINUS || top_term == SYM_NOT){ //pravidlo E::-E, E::!E
                StackNode *operand = stack_pop(&stack);
                StackNode *op = stack_pop(&stack);
                if(operand == NULL || op == NULL){
                    *err = ERR_SYNTAX;
                    if(operand != NULL){
                        ast_free(operand->ast_node);
                        free(operand);                        
                    }
                    if(op != NULL){
                        ast_free(op->ast_node);
                        free(op);                        
                    }
                    break;
                }

                if(operand->symbol != SYM_EXPR || op->symbol != top_term || operand->ast_node == NULL) {
                    *err = ERR_SYNTAX;
                    ast_free(operand->ast_node);
                    free(operand);
                    ast_free(op->ast_node);
                    free(op);
                    break;
                }

                AstNode *new_ast = ast_new(NODE_UNARY_OPERATION,op->line);
                if(new_ast == NULL) {
                    *err = ERR_INTERNAL;
                    ast_free(operand->ast_node);
                    free(operand);
                    ast_free(op->ast_node);
                    free(op);
                    break;
                }

                new_ast->as.unary.op = top_term == SYM_NOT ? UNARY_NOT : UNARY_MINUS;
                new_ast->as.unary.operand = operand->ast_node;

                free(operand);
                free(op);

                if(stack_push(&stack,SYM_EXPR,0,new_ast) != 0) {
                    ast_free(new_ast);
                    *err = ERR_INTERNAL;
                    break;
                }

            }else{ //pravidlo E::E op E

                StackNode *right = stack_pop(&stack);
                StackNode *op = stack_pop(&stack);
                StackNode *left = stack_pop(&stack);
                
                if(left == NULL || right == NULL || op == NULL) {
                    *err = ERR_SYNTAX;
                    if(left != NULL){
                        ast_free(left->ast_node);
                        free(left);                        
                    }
                    if(right != NULL){
                        ast_free(right->ast_node);
                        free(right);                        
                    }
                    if(op != NULL){
                        ast_free(op->ast_node);
                        free(op);                        
                    }
                    break;
                }
                if(left->symbol != SYM_EXPR || right->symbol != SYM_EXPR) {
                    *err = ERR_SYNTAX;
                    ast_free(right->ast_node);
                    free(right);
                    ast_free(op->ast_node);
                    free(op);
                    ast_free(left->ast_node);
                    free(left);                    
                    break;
                }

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
                }else if (op->symbol == SYM_EQ)
                {
                    if (op->token_type  == T_EQ)
                    {
                        bin_op = BIN_EQ;
                    }else{
                        bin_op = BIN_NE;
                    }
                }else if (op->symbol == SYM_AND)
                {
                    bin_op = BIN_AND;
                }else if (op->symbol == SYM_OR)
                {
                    bin_op = BIN_OR;
                }else{
                    *err = ERR_SYNTAX;
                    ast_free(right->ast_node);
                    free(right);                    
                    ast_free(op->ast_node);
                    free(op);                                        
                    ast_free(left->ast_node);
                    free(left);
                    break;
                }

                AstNode *new_ast = ast_new(NODE_BIN_OPERATION,op->line);
                if(new_ast == NULL) {
                    *err = ERR_INTERNAL;
                    ast_free(left->ast_node);
                    ast_free(right->ast_node);
                    ast_free(op->ast_node);
                    free(right);
                    free(op);
                    free(left);
                    break;
                }

                new_ast->as.binary.op = bin_op;
                new_ast->as.binary.left = left->ast_node;
                new_ast->as.binary.right = right->ast_node;

                free(right);
                free(op);
                free(left);

                if(stack_push(&stack,SYM_EXPR,0,new_ast) != 0) {
                    ast_free(new_ast);
                    *err = ERR_INTERNAL;
                    break;
                }
            }                                    
        }else
        {
            *err = ERR_SYNTAX;
            break;
        }       
    }
    stack_free(&stack);
    return NULL; 
}
