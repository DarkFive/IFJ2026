#include "scanner.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
    char *data;
    size_t length;
    size_t capacity;
} Buffer;

/// Reads the next character and counts lines.
static int next_char(Scanner *s) {
    int c;
    if (s->returned_count > 0) {
        s->returned_count--;
        c = s->returned[s->returned_count];
    } else {
        c = fgetc(s->input);
    }

    if (c == '\n') {
        s->line++;
    }
    return c;
}

/// Puts a character back so it is read again. Up to 4 at once.
static void unget_char(Scanner *s, int c) {
    if (c == EOF || s->returned_count == 4) {
        return;
    }
    if (c == '\n') {
        s->line--;
    }
    s->returned[s->returned_count] = c;
    s->returned_count++;
}

/// Adds a character to the buffer and makes the buffer bigger when full.
static ErrorCode buffer_add(Buffer *b, char c) {
    if (b->length + 2 > b->capacity) {
        size_t new_capacity = b->capacity * 2;
        if (new_capacity == 0) {
            new_capacity = 32;
        }
        char *new_data = realloc(b->data, new_capacity);
        if (new_data == NULL) {
            return ERR_INTERNAL;
        }
        b->data = new_data;
        b->capacity = new_capacity;
    }
    b->data[b->length] = c;
    b->length++;
    b->data[b->length] = '\0';
    return ERR_OK;
}

/// Tells if a word is a keyword. Returns T_IDENT if it is not.
static TokenType keyword_type(const char *word) {
    if (strcmp(word, "def") == 0) return KW_DEF;
    if (strcmp(word, "do") == 0) return KW_DO;
    if (strcmp(word, "Double") == 0) return KW_DOUBLE;
    if (strcmp(word, "else") == 0) return KW_ELSE;
    if (strcmp(word, "if") == 0) return KW_IF;
    if (strcmp(word, "import") == 0) return KW_IMPORT;
    if (strcmp(word, "Int") == 0) return KW_INT;
    if (strcmp(word, "return") == 0) return KW_RETURN;
    if (strcmp(word, "String") == 0) return KW_STRING;
    if (strcmp(word, "then") == 0) return KW_THEN;
    if (strcmp(word, "Unit") == 0) return KW_UNIT;
    if (strcmp(word, "val") == 0) return KW_VAL;
    if (strcmp(word, "var") == 0) return KW_VAR;
    if (strcmp(word, "while") == 0) return KW_WHILE;
    if (strcmp(word, "Boolean") == 0) return KW_BOOLEAN;
    if (strcmp(word, "case") == 0) return KW_CASE;
    if (strcmp(word, "class") == 0) return KW_CLASS;
    if (strcmp(word, "extension") == 0) return KW_EXTENSION;
    if (strcmp(word, "for") == 0) return KW_FOR;
    if (strcmp(word, "List") == 0) return KW_LIST;
    if (strcmp(word, "match") == 0) return KW_MATCH;
    if (strcmp(word, "type") == 0) return KW_TYPE;
    if (strcmp(word, "true") == 0) return KW_TRUE;
    if (strcmp(word, "false") == 0) return KW_FALSE;
    return T_IDENT;
}

typedef enum {
    S_START
} State;

/// Skips spaces and comments, then reads one token, EOL or EOF.
static ErrorCode read_lexeme(Scanner *s, Token *token) {
    (void)unget_char;
    (void)buffer_add;
    (void)keyword_type;

    State state = S_START;
    Buffer text = {NULL, 0, 0};

    while (true) {
        int c = next_char(s);

        switch (state) {
        case S_START:
            if (c == EOF) {
                token->type = T_EOF;
                return ERR_OK;
            }
            if (c == '\n') {
                token->type = T_EOL;
                return ERR_OK;
            }
            if (c == ',' || c == ':' || c == ';' || c == '.' || c == '(' ||
                c == ')' || c == '[' || c == ']') {
                token->type = (c == ',') ? T_COMMA
                                : (c == ':') ? T_COLON
                                : (c == ';') ? T_SEMICOLON
                                : (c == '.') ? T_DOT
                                : (c == '(') ? T_LPAREN
                                : (c == ')') ? T_RPAREN
                                : (c == '[') ? T_LBRACKET
                                : T_RBRACKET;
                return ERR_OK;
            }
            if (c == '+' || c == '-' || c == '*' || c == '/' ||
                c == '<' || c == '>' || c == '=' || c == '!') {
                token->type = (c == '+') ? T_PLUS
                                : (c == '-') ? T_MINUS
                                : (c == '*') ? T_MUL
                                : (c == '/') ? T_DIV
                                : (c == '<') ? T_LESS
                                : (c == '>') ? T_GREATER
                                : (c == '=') ? T_EQ
                                : T_NOT_EQ;
                return ERR_OK;
            }
            if (c == '@') {
                token->type = T_AT_MAIN;
                return ERR_OK;
            }
            if (c == '&') {
                token->type = T_AND;
                return ERR_OK;
            }
            if (c == '|') {
                int next = next_char(s);
                if (next == '|') {
                    token->type = T_OR;
                    return ERR_OK;
                } else {
                    unget_char(s, next);
                    token->type = T_PIPE;
                    return ERR_OK;
                }
            }
            if (c == '-') {
                int next = next_char(s);
                if (next == '>') {
                    token->type = T_ARROW;
                    return ERR_OK;
                } else {
                    unget_char(s, next);
                    token->type = T_MINUS;
                    return ERR_OK;
                }
            }
            if (c == '<') {
                int next = next_char(s);
                if (next == '-') {
                    token->type = T_LARROW;
                    return ERR_OK;
                } else {
                    unget_char(s, next);
                    token->type = T_LESS;
                    return ERR_OK;
                }
            }
            free(text.data);
            error_report(ERR_LEX, s->line, "unknown character '%c'", c);
            return ERR_LEX;
        }
    }
}

ErrorCode get_token(Scanner *s, Token *token) {
    while (true) {
        if (s->has_waiting) {
            int top = s->indent_stack[s->indent_count - 1];
            memset(token, 0, sizeof(*token));
            token->line = s->waiting.line;

            if (s->waiting_indent > top) {
                if (s->indent_count == s->indent_capacity) {
                    int new_capacity = s->indent_capacity * 2;
                    int *new_stack =
                        realloc(s->indent_stack, new_capacity * sizeof(int));
                    if (new_stack == NULL) {
                        return ERR_INTERNAL;
                    }
                    s->indent_stack = new_stack;
                    s->indent_capacity = new_capacity;
                }
                s->indent_stack[s->indent_count] = s->waiting_indent;
                s->indent_count++;
                token->type = T_INDENT;
                s->last_type = T_INDENT;
                return ERR_OK;
            }

            if (s->waiting_indent < top) {
                s->indent_count--;
                if (s->indent_stack[s->indent_count - 1] < s->waiting_indent) {
                    error_report(ERR_LEX, token->line, "indentation does not match any open block");
                    return ERR_LEX;
                }
                token->type = T_DEDENT;
                s->last_type = T_DEDENT;
                return ERR_OK;
            }

            *token = s->waiting;
            s->has_waiting = false;
            s->last_type = token->type;
            return ERR_OK;
        }

        if (s->reached_eof) {
            memset(token, 0, sizeof(*token));
            token->type = T_EOF;
            token->line = s->line;
            s->last_type = T_EOF;
            return ERR_OK;
        }

        bool first_on_line = s->line_start;
        bool has_tab = false;
        int indent = 0;
        if (first_on_line) {
            int c = next_char(s);
            while (c == ' ' || c == '\t') {
                if (c == '\t') {
                    has_tab = true;
                }
                indent++;
                c = next_char(s);
            }
            unget_char(s, c);
        }

        memset(token, 0, sizeof(*token));
        token->line = s->line;
        ErrorCode error = read_lexeme(s, token);
        if (error != ERR_OK) {
            free(token->str);
            token->str = NULL;
            return error;
        }

        if (token->type == T_EOL) {
            s->line_start = true;
            if (s->paren_depth > 0 || s->last_type == T_EOL) {
                continue;
            }
            token->line = s->last_line;
            s->last_type = T_EOL;
            return ERR_OK;
        }

        if (token->type == T_EOF) {
            s->reached_eof = true;
            s->waiting = *token;
            s->waiting_indent = 0;
            s->has_waiting = true;
            if (s->last_type != T_EOL) {
                token->type = T_EOL;
                token->line = s->last_line;
                s->last_type = T_EOL;
                return ERR_OK;
            }
            continue;
        }

        int depth_before = s->paren_depth;
        if (token->type == T_LPAREN || token->type == T_LBRACKET) {
            s->paren_depth++;
        }
        if ((token->type == T_RPAREN || token->type == T_RBRACKET) &&
            s->paren_depth > 0) {
            s->paren_depth--;
        }
        s->last_line = token->line;

        if (!first_on_line) {
            s->last_type = token->type;
            return ERR_OK;
        }

        s->line_start = false;

        if (has_tab) {
            free(token->str);
            token->str = NULL;
            error_report(ERR_LEX, token->line, "tab character in indentation, only spaces are allowed");
            return ERR_LEX;
        }

        if (depth_before > 0) {
            if (indent <= s->line_indent) {
                free(token->str);
                token->str = NULL;
                error_report(ERR_LEX, token->line, "line inside parentheses must be indented more than the start of the statement");
                return ERR_LEX;
            }
            s->last_type = token->type;
            return ERR_OK;
        }

        s->line_indent = indent;
        s->waiting = *token;
        s->waiting_indent = indent;
        s->has_waiting = true;
    }
}

ErrorCode scanner_init(Scanner *s, FILE *input) {
    memset(s, 0, sizeof(*s));
    s->input = input;
    s->line = 1;

    s->indent_capacity = 16;
    s->indent_stack = malloc(s->indent_capacity * sizeof(int));
    if (s->indent_stack == NULL) {
        return ERR_INTERNAL;
    }
    s->indent_stack[0] = 0;
    s->indent_count = 1;

    s->line_start = true;
    s->last_type = T_EOL;
    s->last_line = 1;
    return ERR_OK;
}

void scanner_free(Scanner *s) {
    if (s->has_waiting) {
        free(s->waiting.str);
        s->waiting.str = NULL;
        s->has_waiting = false;
    }
    free(s->indent_stack);
    s->indent_stack = NULL;
}
