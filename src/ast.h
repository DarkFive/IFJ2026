#ifndef IFJ26_AST_H
#define IFJ26_AST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "error.h"

typedef enum {
    TYPE_NONE, // typ nie je uvedeny v zdrojovom kode
    TYPE_INT,
    TYPE_DOUBLE,
    TYPE_STRING,
    TYPE_UNIT,
    TYPE_BOOL // vysledok porovnania
} AstType;

typedef enum {
    NODE_PROGRAM,
    NODE_FUNCTION,

    NODE_BLOCK,
    NODE_VAR_DEF,
    NODE_ASSIGN,
    NODE_RETURN,
    NODE_WHILE,
    NODE_IF,
    NODE_STANDALONE_EXPR,

    NODE_INT_LITERAL,
    NODE_DOUBLE_LITERAL,
    NODE_STRING_LITERAL,
    NODE_BOOL_LITERAL,
    NODE_UNIT_LITERAL,
    NODE_IDENT,
    NODE_UNARY_OPERATION,
    NODE_BIN_OPERATION,
    NODE_FUNCTION_CALL
} AstNodeKind;

typedef enum {
    UNARY_MINUS,
    UNARY_NOT
} AstUnaryOp;

typedef enum {
    BIN_ADD,
    BIN_SUB,
    BIN_MUL,
    BIN_DIV,
    BIN_LT, 
    BIN_LE, 
    BIN_GT, 
    BIN_GE, 
    BIN_EQ,
    BIN_NE,
    BIN_AND,
    BIN_OR
} AstBinaryOp;

typedef struct AstNode AstNode;

// definovany v symtable.h
struct Symbol;

typedef struct {
    AstNode **items;
    size_t count;
    size_t capacity;
} AstNodeList;

typedef struct {
    char *name;
    AstType type;
    int line;
    struct Symbol *sym; // vyplni semantika
} AstParam;

typedef struct {
    AstParam *items;
    size_t count;
    size_t capacity;
} AstParamList;

struct AstNode {
    AstNodeKind kind;
    int line;
    AstType value_type; // vyplni semantika
    // vyplni semantika pre NODE_FUNCTION, NODE_VAR_DEF, NODE_ASSIGN,
    // NODE_IDENT a NODE_FUNCTION_CALL, inak NULL
    struct Symbol *sym;

    union {
        long long int_value;
        double double_value;
        char *string_value;
        char *ident;

        struct {
            AstNodeList functions;
        } program;

        struct {
            char *name;
            bool is_main;
            AstParamList params;
            AstType return_type; // TYPE_NONE, ak nie je uvedeny
            AstNode *body;
        } function;

        struct {
            AstNodeList statements;
        } block;

        struct {
            char *name;
            AstType declared_type; // TYPE_NONE, ak nie je uvedeny
            bool is_mutable;       // var = true, val = false
            AstNode *value;
        } var_def;

        struct {
            char *name;
            AstNode *value;
        } assign;

        struct {
            AstNode *value; // NULL pri samostatnom return
        } return_stmt;

        struct {
            AstNode *condition;
            AstNode *body;
        } while_stmt;

        struct {
            AstNode *condition;
            AstNode *then_block;
            AstNode *else_block; // NULL, ak chyba else
        } if_stmt;

        struct {
            AstNode *expr;
        } standalone_expr;

        struct {
            AstUnaryOp op;
            AstNode *operand;
        } unary;

        struct {
            AstBinaryOp op;
            AstNode *left;
            AstNode *right;
        } binary;

        struct {
            char *name;
            AstNodeList args;
        } call;
    } as;
};

// vytvori novy vynulovany uzol, pri nedostatku pamate vrati NULL
AstNode *ast_new(AstNodeKind kind, int line);

// prida uzol na koniec zoznamu, pri nedostatku pamate vrati ERR_INTERNAL
ErrorCode ast_list_push(AstNodeList *list, AstNode *node);

// prida parameter na koniec zoznamu, pri nedostatku pamate vrati ERR_INTERNAL
ErrorCode ast_param_push(AstParamList *list, char *name, AstType type, int line);

// uvolni uzol so vsetkymi potomkami a retazcami, NULL je povolene
void ast_free(AstNode *node);

// vypise strom na ladenie, depth = uroven odsadenia
void ast_print(const AstNode *node, FILE *out, int depth);

#endif
