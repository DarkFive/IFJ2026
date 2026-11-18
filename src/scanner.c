#include "scanner.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    char *data;
    size_t length;
    size_t capacity;
    bool failed;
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

/// Adds a character to the buffer. Sets failed when memory runs out.
///AI Write a helper function buffer_add that appends a single character to a dynamically growing string buffer.
static void buffer_add(Buffer *b, char c) {
    if (b->failed) {
        return;
    }
    if (b->length + 2 > b->capacity) {
        size_t new_capacity = b->capacity * 2;
        if (new_capacity == 0) {
            new_capacity = 32;
        }
        char *new_data = realloc(b->data, new_capacity);
        if (new_data == NULL) {
            b->failed = true;
            return;
        }
        b->data = new_data;
        b->capacity = new_capacity;
    }
    b->data[b->length] = c;
    b->length++;
    b->data[b->length] = '\0';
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
    S_START,
    S_IDENT,
    S_INT,
    S_FRACTION,
    S_EXPONENT,
    S_STRING,
    S_STRING_ESCAPE,
    S_MULTILINE_STRING,
    S_LINE_COMMENT,
    S_BLOCK_COMMENT,
    S_AFTER_COMMENT
} State;

/// Skips spaces and comments, then reads one token, EOL or EOF.
static ErrorCode read_lexeme(Scanner *s, Token *token) {
    State state = S_START;
    Buffer text = {NULL, 0, 0, false};
    int comment_depth = 0;
    bool comment_has_newline = false;

    while (true) {
        int c = next_char(s);

        switch (state) {
        case S_START:
            if (c == ' ' || c == '\t') {
                continue;
            }
            if (c == EOF) {
                token->type = T_EOF;
                return ERR_OK;
            }
            if (c == '\n') {
                token->type = T_EOL;
                return ERR_OK;
            }
            if (isalpha(c) || c == '_') {
                buffer_add(&text, (char)c);
                state = S_IDENT;
                continue;
            }
            if (isdigit(c)) {
                buffer_add(&text, (char)c);
                state = S_INT;
                continue;
            }
            if (c == '.') {
                int next = next_char(s);
                unget_char(s, next);
                if (isdigit(next)) {
                    buffer_add(&text, '.');
                    state = S_FRACTION;
                    continue;
                }
            }
            if (c == '"') {
                int second = next_char(s);
                if (second != '"') {
                    unget_char(s, second);
                    state = S_STRING;
                    continue;
                }
                int third = next_char(s);
                if (third == '"') {
                    state = S_MULTILINE_STRING;
                    continue;
                }
                unget_char(s, third);
                token->type = T_STRING;
                token->str = calloc(1, 1);
                if (token->str == NULL) {
                    return ERR_INTERNAL;
                }
                return ERR_OK;
            }
            if (c == '/') {
                int next = next_char(s);
                if (next == '/') {
                    state = S_LINE_COMMENT;
                    continue;
                }
                if (next == '*') {
                    comment_depth = 1;
                    comment_has_newline = false;
                    state = S_BLOCK_COMMENT;
                    continue;
                }
                unget_char(s, next);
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
            if (c == '+' || c == '-' || c == '*' || c == '/' || c == '!') {
                token->type = (c == '+') ? T_PLUS
                                : (c == '-') ? T_MINUS
                                : (c == '*') ? T_MUL
                                : (c == '/') ? T_DIV
                                : T_NOT;
                int next = next_char(s);
                if (c == '!' && next == '=') {
                    token->type = T_NOT_EQ;
                    return ERR_OK;
                } else if (c == '+' && next == '+') {
                    token->type = T_CONCAT;
                    return ERR_OK;
                } else if (c == '+' && next == '=') {
                    token->type = T_PLUS_EQ;
                    return ERR_OK;
                } else if (c == '-' && next == '=') {
                    token->type = T_MINUS_EQ;
                    return ERR_OK;
                } else if (c == '*' && next == '=') {
                    token->type = T_MUL_EQ;
                    return ERR_OK;
                } else if (c == '/' && next == '=') {
                    token->type = T_DIV_EQ;
                    return ERR_OK;
                } else {
                    unget_char(s, next);
                }
                return ERR_OK;
            }
            if (c == '@') {
                int next = next_char(s);
                if (next == 'm' && next_char(s) == 'a' &&
                    next_char(s) == 'i' && next_char(s) == 'n') {
                    token->type = T_AT_MAIN;
                    return ERR_OK;
                }
                error_report(ERR_LEX, s->line, "expected main after @");
                return ERR_LEX;
            }
            if (c == '&') {
                int next = next_char(s);
                if (next == '&') {
                    token->type = T_AND;
                    return ERR_OK;
                }
                error_report(ERR_LEX, s->line, "expected & after &");
                return ERR_LEX;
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
            if (c == '<') {
                int next = next_char(s);
                if (next == '-') {
                    token->type = T_LARROW;
                    return ERR_OK;
                } else if (next == '=') {
                    token->type = T_LESS_EQ;
                    return ERR_OK;
                } else {
                    unget_char(s, next);
                    token->type = T_LESS;
                    return ERR_OK;
                }
            }
            if (c == '>') {
                int next = next_char(s);
                if (next == '=') {
                    token->type = T_GREATER_EQ;
                    return ERR_OK;
                } else {
                    unget_char(s, next);
                    token->type = T_GREATER;
                    return ERR_OK;
                }
            }
            if (c == '=') {
                int next = next_char(s);
                if (next == '=') {
                    token->type = T_EQ;
                    return ERR_OK;
                } else if (next == '>') {
                    token->type = T_ARROW;
                    return ERR_OK;
                } else {
                    unget_char(s, next);
                    token->type = T_ASSIGN;
                    return ERR_OK;
                }
            }
            error_report(ERR_LEX, s->line, "unknown character '%c'", c);
            return ERR_LEX;

        case S_IDENT:
            if (isalnum(c) || c == '_') {
                buffer_add(&text, (char)c);
                continue;
            }
            unget_char(s, c);
            if (text.failed) {
                free(text.data);
                return ERR_INTERNAL;
            }
            if (strcmp(text.data, "_") == 0) {
                free(text.data);
                token->type = T_UNDERSCORE;
                return ERR_OK;
            }
            token->type = keyword_type(text.data);
            if (token->type == T_IDENT) {
                token->str = text.data;
            } else {
                free(text.data);
            }
            return ERR_OK;

        case S_INT:
        case S_FRACTION:
        case S_EXPONENT:
            if (isdigit(c)) {
                buffer_add(&text, (char)c);
                continue;
            }
            if (c == '_') {
                int next = next_char(s);
                while (next == '_') {
                    next = next_char(s);
                }
                if (!isdigit(next)) {
                    free(text.data);
                    error_report(ERR_LEX, token->line, "underscore in a number must be between two digits");
                    return ERR_LEX;
                }
                buffer_add(&text, (char)next);
                continue;
            }
            if (c == '.' && state == S_INT) {
                int next = next_char(s);
                if (isdigit(next)) {
                    buffer_add(&text, '.');
                    buffer_add(&text, (char)next);
                    state = S_FRACTION;
                    continue;
                }
                unget_char(s, next);
            }
            if ((c == 'e' || c == 'E') && state != S_EXPONENT) {
                int sign = next_char(s);
                int digit = sign;
                if (sign == '+' || sign == '-') {
                    digit = next_char(s);
                }
                if (isdigit(digit)) {
                    buffer_add(&text, 'e');
                    if (sign != digit) {
                        buffer_add(&text, (char)sign);
                    }
                    buffer_add(&text, (char)digit);
                    state = S_EXPONENT;
                    continue;
                }
                if (sign != digit) {
                    unget_char(s, digit);
                }
                unget_char(s, sign);
            }

            bool has_suffix = false;
            if (c == 'd' || c == 'D') {
                int next = next_char(s);
                unget_char(s, next);
                if (!isalnum(next) && next != '_') {
                    has_suffix = true;
                }
            }
            if (!has_suffix) {
                unget_char(s, c);
            }

            if (text.failed) {
                free(text.data);
                return ERR_INTERNAL;
            }
            if (state == S_INT && !has_suffix) {
                long long value = strtoll(text.data, NULL, 10);
                if (text.length > 1 && text.data[0] == '0' && value != 0) {
                    free(text.data);
                    error_report(ERR_LEX, token->line, "integer literal must not start with zero");
                    return ERR_LEX;
                }
                token->type = T_INT;
                token->int_value = value;
            } else {
                token->type = T_DOUBLE;
                token->double_value = strtod(text.data, NULL);
            }
            free(text.data);
            return ERR_OK;

        case S_STRING:
            if (c == '"') {
                if (text.failed) {
                    free(text.data);
                    return ERR_INTERNAL;
                }
                token->type = T_STRING;
                token->str = text.data;
                return ERR_OK;
            }
            if (c == '\\') {
                state = S_STRING_ESCAPE;
                continue;
            }
            if (c == '\n' || c == EOF) {
                free(text.data);
                error_report(ERR_LEX, token->line, "string is not closed before the end of the line");
                return ERR_LEX;
            }
            buffer_add(&text, (char)c);
            continue;

        case S_STRING_ESCAPE:
            if (c == 'n') {
                buffer_add(&text, '\n');
            } else if (c == 'r') {
                buffer_add(&text, '\r');
            } else if (c == 't') {
                buffer_add(&text, '\t');
            } else if (c == '"') {
                buffer_add(&text, '"');
            } else if (c == '\\') {
                buffer_add(&text, '\\');
            } else {
                free(text.data);
                error_report(ERR_LEX, token->line, "unknown escape sequence in a string");
                return ERR_LEX;
            }
            state = S_STRING;
            continue;

        case S_MULTILINE_STRING:
            if (c == EOF) {
                free(text.data);
                error_report(ERR_LEX, token->line, "multi-line string is not closed");
                return ERR_LEX;
            }
            if (c == '"') {
                int second = next_char(s);
                int third = next_char(s);
                if (second == '"' && third == '"') {
                    int extra = next_char(s);
                    while (extra == '"') {
                        buffer_add(&text, '"');
                        extra = next_char(s);
                    }
                    unget_char(s, extra);

                    if (text.failed) {
                        free(text.data);
                        return ERR_INTERNAL;
                    }
                    token->type = T_STRING;
                    token->str = text.data;
                    if (token->str == NULL) {
                        token->str = calloc(1, 1);
                        if (token->str == NULL) {
                            return ERR_INTERNAL;
                        }
                    }
                    return ERR_OK;
                }
                unget_char(s, third);
                unget_char(s, second);
            }
            buffer_add(&text, (char)c);
            continue;

        case S_LINE_COMMENT:
            if (c == '\n' || c == EOF) {
                token->type = T_EOL;
                return ERR_OK;
            }
            continue;

        case S_BLOCK_COMMENT:
            if (c == EOF) {
                error_report(ERR_LEX, token->line, "block comment is not closed");
                return ERR_LEX;
            }
            if (c == '\n') {
                comment_has_newline = true;
                continue;
            }
            if (c == '/') {
                int next = next_char(s);
                if (next == '*') {
                    comment_depth++;
                } else {
                    unget_char(s, next);
                }
                continue;
            }
            if (c == '*') {
                int next = next_char(s);
                if (next != '/') {
                    unget_char(s, next);
                    continue;
                }
                comment_depth--;
                if (comment_depth == 0) {
                    if (comment_has_newline) {
                        state = S_AFTER_COMMENT;
                    } else {
                        state = S_START;
                    }
                }
            }
            continue;

        case S_AFTER_COMMENT:
            if (c == ' ' || c == '\t') {
                continue;
            }
            if (c == '\n' || c == EOF) {
                token->type = T_EOL;
                return ERR_OK;
            }
            if (c == '/') {
                int next = next_char(s);
                if (next == '/') {
                    state = S_LINE_COMMENT;
                    continue;
                }
                if (next == '*') {
                    comment_depth = 1;
                    state = S_BLOCK_COMMENT;
                    continue;
                }
            }
            error_report(ERR_LEX, s->line, "no token is allowed after a multi-line block comment");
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
