#ifndef IFJ26_AST_H
#define IFJ26_AST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#include "error.h"

typedef enum {
    TYPE_NONE, // type not written in the source
    TYPE_INT,
    TYPE_DOUBLE,
    TYPE_STRING,
    TYPE_UNIT,
    TYPE_BOOL // result of a comparison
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
    AstType value_type; // filled in by semantics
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
            AstType return_type; // TYPE_NONE when not written
            AstNode *body;
        } function;

        struct {
            AstNodeList statements;
        } block;

        struct {
            char *name;
            AstType declared_type; // TYPE_NONE when not written
            bool is_mutable;       // var = true, val = false
            AstNode *value;
        } var_def;

        struct {
            char *name;
            AstNode *value;
        } assign;

        struct {
            AstNode *value; // NULL for plain return
        } return_stmt;

        struct {
            AstNode *condition;
            AstNode *body;
        } while_stmt;

        struct {
            AstNode *condition;
            AstNode *then_block;
            AstNode *else_block; // NULL when else is missing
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

// creates a new zeroed node, returns NULL when out of memory
AstNode *ast_new(AstNodeKind kind, int line);

// adds node to the end of list, returns ERR_INTERNAL when out of memory
ErrorCode ast_list_push(AstNodeList *list, AstNode *node);

// adds parameter to the end of list, returns ERR_INTERNAL when out of memory
ErrorCode ast_param_push(AstParamList *list, char *name, AstType type, int line);

// frees node with all its children and strings, NULL is allowed
void ast_free(AstNode *node);

// prints the tree for debugging, depth = indentation level
void ast_print(const AstNode *node, FILE *out, int depth);

#endif
