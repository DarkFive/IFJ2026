#ifndef IFJ26_SCANNER_H
#define IFJ26_SCANNER_H

#include <stdbool.h>
#include <stdio.h>

#include "error.h"

typedef enum {
    T_EOF,
    T_EOL,
    T_INDENT,
    T_DEDENT,

    T_IDENT,
    T_INT,
    T_DOUBLE,
    T_STRING,

    KW_DEF,
    KW_DO,
    KW_DOUBLE,
    KW_ELSE,
    KW_IF,
    KW_IMPORT,
    KW_INT,
    KW_RETURN,
    KW_STRING,
    KW_THEN,
    KW_UNIT,
    KW_VAL,
    KW_VAR,
    KW_WHILE,
    KW_BOOLEAN,
    KW_CASE,
    KW_CLASS,
    KW_EXTENSION,
    KW_FOR,
    KW_LIST,
    KW_MATCH,
    KW_TYPE,
    KW_TRUE,
    KW_FALSE,

    T_AT_MAIN,

    T_PLUS,
    T_MINUS,
    T_MUL,
    T_DIV,
    T_LESS,
    T_LESS_EQ,
    T_GREATER,
    T_GREATER_EQ,
    T_EQ,
    T_NOT_EQ,
    T_PLUS_EQ,
    T_MINUS_EQ,
    T_MUL_EQ,
    T_DIV_EQ,
    T_ASSIGN,

    T_LPAREN,
    T_RPAREN,
    T_COMMA,
    T_COLON,
    T_SEMICOLON,
    T_DOT,

    T_NOT,
    T_AND,
    T_OR,
    T_LARROW,
    T_ARROW,
    T_PIPE,
    T_LBRACKET,
    T_RBRACKET,
    T_CONCAT,
    T_UNDERSCORE
} TokenType;

typedef struct {
    TokenType type;
    char *str;
    long long int_value;
    double double_value;
    int line;
} Token;

typedef struct {
    FILE *input;
    int line;
    int column;
    int returned[4];
    int returned_count;

    int *indent_stack;
    int indent_count;
    int indent_capacity;
    int line_indent;
    int paren_depth;
    bool line_start;
    bool reached_eof;

    TokenType last_type;
    int last_line;

    bool has_waiting;
    Token waiting;
    int waiting_indent;
} Scanner;

/// Prepares the scanner to read from the given file.
ErrorCode scanner_init(Scanner *s, FILE *input);

/// Frees memory used by the scanner.
void scanner_free(Scanner *s);

/// Gives the next token. Free its str later with free().
ErrorCode get_token(Scanner *s, Token *token);

#endif
