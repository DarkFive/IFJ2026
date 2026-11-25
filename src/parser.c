#include "parser.h"

#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#include "ast.h"
#include "expr.h"
#include "scanner.h"
#include "semantic.h"
#include "symtable.h"
#include "codegen.h"

static Scanner scanner; // lexikalni analyzator, ze ktereho cteme tokeny
static Token token;     // aktualni token, podle nej se rozhodujeme

// ===========================================================================
// Pomocne funkce
// ===========================================================================

// Nacte dalsi token do promenne token.
static ErrorCode next_token(void) {
    free(token.str);
    token.str = NULL;
    return get_token(&scanner, &token);
}

// Vypise syntaktickou chybu na aktualnim radku a vrati kod 2.
static ErrorCode syntax_error(const char *expected) {
    error_report(ERR_SYNTAX, token.line, "expected %s", expected);
    return ERR_SYNTAX;
}

// Aktualni token musi byt typu type. Kdyz je, preskoci ho,
// jinak je to syntakticka chyba.
static ErrorCode expect(TokenType type, const char *what) {
    if (token.type != type) {
        return syntax_error(what);
    }
    return next_token();
}

// <expression>: zpracuje vyraz precedencni analyzou (expr.c).
// Pred volanim: token = prvni token vyrazu.
// Po navratu:   token = prvni token ZA vyrazem (then, do, konec radku...).
static ErrorCode parse_expr(AstNode **out) {
    ErrorCode err = ERR_OK;
    *out = parse_expression(&scanner, &token, &err);
    if (*out == NULL && err == ERR_OK) {
        err = ERR_SYNTAX; // pro jistotu, kdyby expr.c chybu nenastavil
    }
    return err;
}

static ErrorCode parse_program(AstNode **out);                        // 1
static ErrorCode parse_function_list(AstNodeList *list);              // 2-3
static ErrorCode parse_function_def(AstNode **out);                   // 4
static ErrorCode parse_main_annotation(bool *is_main);                // 5-6
static ErrorCode parse_params(AstParamList *params);                  // 7-8
static ErrorCode parse_type_annotation(AstType *out);                 // 9-10
static ErrorCode parse_function_body(AstNode **out);                  // 11-12
static ErrorCode parse_opt_newline(void);                             // 13-14
static ErrorCode parse_param(AstParamList *params);                   // 15
static ErrorCode parse_more_params(AstParamList *params);             // 16-17
static ErrorCode parse_type(AstType *out);                            // 18-21
static ErrorCode parse_block(AstNode **out);                          // 22
static ErrorCode parse_statement_list(AstNodeList *list);             // 23
static ErrorCode parse_statement(AstNode **out);                      // 24-29
static ErrorCode parse_more_statements(AstNodeList *list);            // 30-31
static ErrorCode parse_var_kind(bool *is_mutable);                    // 32-33
static ErrorCode parse_statement_end(void);                           // 34-35
static ErrorCode parse_after_identifier(AstNode *expr, AstNode **out); // 36-37
static ErrorCode parse_return_value(AstNode **out);                   // 38-39

// pomocne funkce pro jednotliva pravidla prikazu (24-29)
static ErrorCode parse_var_def(AstNode **out);
static ErrorCode parse_ident_statement(AstNode **out);
static ErrorCode parse_return(AstNode **out);
static ErrorCode parse_while(AstNode **out);
static ErrorCode parse_if(AstNode **out);
static ErrorCode parse_else_if(AstNode **out);
static ErrorCode parse_expression_statement(AstNode **out);
static ErrorCode add_statement(AstNodeList *list);
static ErrorCode finish_expression_statement(AstNode *expr, AstNode **out);


// 1: <program> -> KW_IMPORT T_IDENT T_DOT T_MUL T_EOL <function_list> T_EOF
static ErrorCode parse_program(AstNode **out) {
    AstNode *program = ast_new(NODE_PROGRAM, token.line);
    if (program == NULL) {
        return ERR_INTERNAL;
    }

    // prolog: import ifj26.*
    ErrorCode err = expect(KW_IMPORT, "prolog 'import ifj26.*'");
    // ifj26 je obycejny identifikator, musime zkontrolovat jeho jmeno
    if (err == ERR_OK && (token.type != T_IDENT || strcmp(token.str, "ifj26") != 0)) {
        err = syntax_error("'ifj26' in prolog");
    }
    if (err == ERR_OK) {
        err = next_token();
    }
    if (err == ERR_OK) {
        err = expect(T_DOT, "'.' in prolog");
    }
    if (err == ERR_OK) {
        err = expect(T_MUL, "'*' in prolog");
    }
    if (err == ERR_OK) {
        err = expect(T_EOL, "end of line after prolog");
    }

    // <function_list>
    if (err == ERR_OK) {
        err = parse_function_list(&program->as.program.functions);
    }

    // T_EOF (za nim uz nic neni, takze ho neprecitame)
    if (err == ERR_OK && token.type != T_EOF) {
        err = syntax_error("end of file");
    }

    if (err != ERR_OK) {
        ast_free(program);
        return err;
    }
    *out = program;
    return ERR_OK;
}

// 2: <function_list> -> <function_def> <function_list>
// 3: <function_list> -> ε
static ErrorCode parse_function_list(AstNodeList *list) {
    switch (token.type) {
    case T_AT_MAIN: // pravidlo 2
    case KW_DEF: {
        AstNode *function = NULL;
        ErrorCode err = parse_function_def(&function);
        if (err == ERR_OK) {
            err = ast_list_push(list, function);
            if (err != ERR_OK) {
                ast_free(function);
            }
        }
        if (err != ERR_OK) {
            return err;
        }
        return parse_function_list(list); // a zase <function_list>
    }

    case T_EOF: // pravidlo 3 (ε): uz zadna dalsi funkce
        return ERR_OK;

    default:
        return syntax_error("function definition or end of file");
    }
}

// 4: <function_def> -> <main_annotation> KW_DEF T_IDENT T_LPAREN <params>
//                      T_RPAREN <type_annotation> T_ASSIGN <function_body>
static ErrorCode parse_function_def(AstNode **out) {
    AstNode *function = ast_new(NODE_FUNCTION, token.line);
    if (function == NULL) {
        return ERR_INTERNAL;
    }

    ErrorCode err = parse_main_annotation(&function->as.function.is_main);

    if (err == ERR_OK) {
        function->line = token.line; // radek, kde je 'def'
        err = expect(KW_DEF, "'def'");
    }
    if (err == ERR_OK && token.type != T_IDENT) {
        err = syntax_error("function name");
    }
    if (err == ERR_OK) {
        function->as.function.name = token.str; // jmeno si vezmeme do AST
        token.str = NULL;
        err = next_token();
    }
    if (err == ERR_OK) {
        err = expect(T_LPAREN, "'(' after function name");
    }
    if (err == ERR_OK) {
        err = parse_params(&function->as.function.params);
    }
    if (err == ERR_OK) {
        err = expect(T_RPAREN, "')' after parameters");
    }
    if (err == ERR_OK) {
        err = parse_type_annotation(&function->as.function.return_type);
    }
    if (err == ERR_OK) {
        err = expect(T_ASSIGN, "'=' after function header");
    }
    if (err == ERR_OK) {
        err = parse_function_body(&function->as.function.body);
    }

    if (err != ERR_OK) {
        ast_free(function);
        return err;
    }
    *out = function;
    return ERR_OK;
}

// 5: <main_annotation> -> T_AT_MAIN <opt_newline>
// 6: <main_annotation> -> ε
static ErrorCode parse_main_annotation(bool *is_main) {
    switch (token.type) {
    case T_AT_MAIN: { // pravidlo 5
        *is_main = true;
        ErrorCode err = next_token();
        if (err != ERR_OK) {
            return err;
        }
        return parse_opt_newline();
    }

    case KW_DEF:
        *is_main = false;
        return ERR_OK;

    default:
        return syntax_error("'@main' or 'def'");
    }
}

// 7: <params> -> <param> <more_params>
// 8: <params> -> ε
static ErrorCode parse_params(AstParamList *params) {
    switch (token.type) {
    case T_IDENT: { // pravidlo 7
        ErrorCode err = parse_param(params);
        if (err != ERR_OK) {
            return err;
        }
        return parse_more_params(params);
    }

    case T_RPAREN: // pravidlo 8 (ε): zadne parametry
        return ERR_OK;

    default:
        return syntax_error("parameter name or ')'");
    }
}

// 9:  <type_annotation> -> T_COLON <type>
// 10: <type_annotation> -> ε
static ErrorCode parse_type_annotation(AstType *out) {
    switch (token.type) {
    case T_COLON: { // pravidlo 9
        ErrorCode err = next_token();
        if (err != ERR_OK) {
            return err;
        }
        return parse_type(out);
    }

    case T_ASSIGN: // pravidlo 10 (ε): typ neni napsany
        *out = TYPE_NONE;
        return ERR_OK;

    default:
        return syntax_error("':' or '='");
    }
}

// 11: <function_body> -> <expression> T_EOL
// 12: <function_body> -> <block>
static ErrorCode parse_function_body(AstNode **out) {
    switch (token.type) {
    case T_EOL: // pravidlo 12: viceradkove telo
        return parse_block(out);

    // pravidlo 11: jednoradkove telo = cokoli, cim zacina vyraz.
    case T_IDENT:
    case T_INT:
    case T_DOUBLE:
    case T_STRING:
    case T_LPAREN:
    case T_MINUS:
    case T_NOT:
    case KW_TRUE:
    case KW_FALSE: {
        AstNode *expr = NULL;
        ErrorCode err = parse_expr(&expr);
        if (err == ERR_OK) {
            err = expect(T_EOL, "end of line after function body");
        }
        if (err != ERR_OK) {
            ast_free(expr);
            return err;
        }
        *out = expr;
        return ERR_OK;
    }

    default:
        return syntax_error("function body");
    }
}

// 13: <opt_newline> -> T_EOL
// 14: <opt_newline> -> ε
static ErrorCode parse_opt_newline(void) {
    switch (token.type) {
    case T_EOL:
        return next_token();

    case KW_DEF:
        return ERR_OK;

    default:
        return syntax_error("'def' after '@main'");
    }
}

// 15: <param> -> T_IDENT T_COLON <type>
static ErrorCode parse_param(AstParamList *params) {
    if (token.type != T_IDENT) {
        return syntax_error("parameter name");
    }

    int line = token.line;
    char *name = token.str;
    token.str = NULL;
    AstType type = TYPE_NONE;

    ErrorCode err = next_token();
    if (err == ERR_OK) {
        err = expect(T_COLON, "':' after parameter name");
    }
    if (err == ERR_OK) {
        err = parse_type(&type);
    }
    if (err == ERR_OK) {
        err = ast_param_push(params, name, type, line);
    }

    if (err != ERR_OK) {
        free(name);
    }
    return err;
}

// 16: <more_params> -> T_COMMA <param> <more_params>
// 17: <more_params> -> ε
static ErrorCode parse_more_params(AstParamList *params) {
    switch (token.type) {
    case T_COMMA: { // pravidlo 16
        ErrorCode err = next_token();
        if (err == ERR_OK) {
            err = parse_param(params);
        }
        if (err != ERR_OK) {
            return err;
        }
        return parse_more_params(params);
    }

    case T_RPAREN:
        return ERR_OK;

    default:
        return syntax_error("',' or ')' in parameters");
    }
}

// 18: <type> -> KW_INT
// 19: <type> -> KW_DOUBLE
// 20: <type> -> KW_STRING
// 21: <type> -> KW_UNIT
// 40: <type> -> KW_BOOLEAN
static ErrorCode parse_type(AstType *out) {
    switch (token.type) {
    case KW_INT:
        *out = TYPE_INT;
        return next_token();

    case KW_DOUBLE:
        *out = TYPE_DOUBLE;
        return next_token();

    case KW_STRING:
        *out = TYPE_STRING;
        return next_token();

    case KW_UNIT:
        *out = TYPE_UNIT;
        return next_token();

    case KW_BOOLEAN:
        *out = TYPE_BOOL;
        return next_token();

    default:
        return syntax_error("type (Int, Double, String, Unit or Boolean)");
    }
}

// 22: <block> -> T_EOL T_INDENT <statement_list> T_DEDENT
static ErrorCode parse_block(AstNode **out) {
    AstNode *block = ast_new(NODE_BLOCK, token.line);
    if (block == NULL) {
        return ERR_INTERNAL;
    }

    ErrorCode err = expect(T_EOL, "end of line before block");
    if (err == ERR_OK) {
        err = expect(T_INDENT, "indented block");
    }
    if (err == ERR_OK) {
        err = parse_statement_list(&block->as.block.statements);
    }
    if (err == ERR_OK) {
        err = expect(T_DEDENT, "end of block");
    }

    if (err != ERR_OK) {
        ast_free(block);
        return err;
    }
    *out = block;
    return ERR_OK;
}

// 23: <statement_list> -> <statement> <more_statements>
// (blok nesmi byt prazdny, proto je prvni prikaz povinny)
static ErrorCode parse_statement_list(AstNodeList *list) {
    ErrorCode err = add_statement(list);
    if (err != ERR_OK) {
        return err;
    }
    return parse_more_statements(list);
}

// 24: <statement> -> <var_kind> T_IDENT <type_annotation> T_ASSIGN <expression> <statement_end>
// 25: <statement> -> T_IDENT <after_identifier>
// 26: <statement> -> KW_RETURN <return_value> <statement_end>
// 27: <statement> -> KW_WHILE <expression> KW_DO <block>
// 28: <statement> -> KW_IF <expression> KW_THEN <block> <else_part>
// 29: <statement> -> <expression_without_id> <statement_end>
static ErrorCode parse_statement(AstNode **out) {
    switch (token.type) {
    case KW_VAL: // pravidlo 24
    case KW_VAR:
        return parse_var_def(out);

    case T_IDENT: // pravidlo 25
        return parse_ident_statement(out);

    case KW_RETURN: // pravidlo 26
        return parse_return(out);

    case KW_WHILE: // pravidlo 27
        return parse_while(out);

    case KW_IF: // pravidlo 28
        return parse_if(out);

    // pravidlo 29: vsechno, cim muze zacinat vyraz, krome jmena
    case T_INT:
    case T_DOUBLE:
    case T_STRING:
    case T_LPAREN:
    case T_MINUS:
    case T_NOT:
    case KW_TRUE:
    case KW_FALSE:
        return parse_expression_statement(out);

    default:
        return syntax_error("statement");
    }
}

// 24: <statement> -> <var_kind> T_IDENT <type_annotation> T_ASSIGN <expression> <statement_end>
static ErrorCode parse_var_def(AstNode **out) {
    AstNode *node = ast_new(NODE_VAR_DEF, token.line);
    if (node == NULL) {
        return ERR_INTERNAL;
    }

    ErrorCode err = parse_var_kind(&node->as.var_def.is_mutable);
    if (err == ERR_OK && token.type != T_IDENT) {
        err = syntax_error("variable name");
    }
    if (err == ERR_OK) {
        node->as.var_def.name = token.str;
        token.str = NULL;
        err = next_token();
    }
    if (err == ERR_OK) {
        err = parse_type_annotation(&node->as.var_def.declared_type);
    }
    if (err == ERR_OK) {
        err = expect(T_ASSIGN, "'=' in variable definition");
    }
    if (err == ERR_OK) {
        err = parse_expr(&node->as.var_def.value);
    }
    if (err == ERR_OK) {
        err = parse_statement_end();
    }

    if (err != ERR_OK) {
        ast_free(node);
        return err;
    }
    *out = node;
    return ERR_OK;
}

// 25: <statement> -> T_IDENT <after_identifier>
//
// Jmeno posleme rovnou do precedencni analyzy. U "x = 5" precte jen "x"
// a zastavi se na '=', protoze '=' do vyrazu nepatri. U "print(x)" nebo
// "x + 1" precte cely vyraz. O zbytku rozhodne <after_identifier>.
static ErrorCode parse_ident_statement(AstNode **out) {
    AstNode *expr = NULL;
    ErrorCode err = parse_expr(&expr);
    if (err != ERR_OK) {
        return err;
    }
    return parse_after_identifier(expr, out);
}

// 26: <statement> -> KW_RETURN <return_value> <statement_end>
static ErrorCode parse_return(AstNode **out) {
    AstNode *node = ast_new(NODE_RETURN, token.line);
    if (node == NULL) {
        return ERR_INTERNAL;
    }

    ErrorCode err = expect(KW_RETURN, "'return'");
    if (err == ERR_OK) {
        err = parse_return_value(&node->as.return_stmt.value);
    }
    if (err == ERR_OK) {
        err = parse_statement_end();
    }

    if (err != ERR_OK) {
        ast_free(node);
        return err;
    }
    *out = node;
    return ERR_OK;
}

// 27: <statement> -> KW_WHILE <expression> KW_DO <block>
static ErrorCode parse_while(AstNode **out) {
    AstNode *node = ast_new(NODE_WHILE, token.line);
    if (node == NULL) {
        return ERR_INTERNAL;
    }

    ErrorCode err = expect(KW_WHILE, "'while'");
    if (err == ERR_OK) {
        err = parse_expr(&node->as.while_stmt.condition);
    }
    if (err == ERR_OK) {
        err = expect(KW_DO, "'do' after while condition");
    }
    if (err == ERR_OK) {
        err = parse_block(&node->as.while_stmt.body);
    }

    if (err != ERR_OK) {
        ast_free(node);
        return err;
    }
    *out = node;
    return ERR_OK;
}

// 28: <statement> -> KW_IF <expression> KW_THEN <block> <else_part>
// 41: <else_part>  -> KW_ELSE <else_body>
// 42: <else_part>  -> ε
// 43: <else_body>  -> <block>
// 44: <else_body>  -> <statement>, kde statement zacina KW_IF (else if)
static ErrorCode parse_if(AstNode **out) {
    AstNode *node = ast_new(NODE_IF, token.line);
    if (node == NULL) {
        return ERR_INTERNAL;
    }

    ErrorCode err = expect(KW_IF, "'if'");
    if (err == ERR_OK) {
        err = parse_expr(&node->as.if_stmt.condition);
    }
    if (err == ERR_OK) {
        err = expect(KW_THEN, "'then' after if condition");
    }
    if (err == ERR_OK) {
        err = parse_block(&node->as.if_stmt.then_block);
    }
    if (err == ERR_OK && token.type == KW_ELSE) {
        err = next_token();
        if (err == ERR_OK && token.type == KW_IF) {
            err = parse_else_if(&node->as.if_stmt.else_block);
        } else if (err == ERR_OK) {
            err = parse_block(&node->as.if_stmt.else_block);
        }
    }

    if (err != ERR_OK) {
        ast_free(node);
        return err;
    }
    *out = node;
    return ERR_OK;
}

// Vetvu "else if" zabali do bloku s jedinym prikazom if, aby else vetva
// bola vzdy blok ako pri obycajnom else
static ErrorCode parse_else_if(AstNode **out) {
    AstNode *block = ast_new(NODE_BLOCK, token.line);
    if (block == NULL) {
        return ERR_INTERNAL;
    }

    AstNode *inner = NULL;
    ErrorCode err = parse_if(&inner);
    if (err == ERR_OK) {
        err = ast_list_push(&block->as.block.statements, inner);
        if (err != ERR_OK) {
            ast_free(inner);
        }
    }

    if (err != ERR_OK) {
        ast_free(block);
        return err;
    }
    *out = block;
    return ERR_OK;
}

// 29: <statement> -> <expression_without_id> <statement_end>
static ErrorCode parse_expression_statement(AstNode **out) {
    AstNode *expr = NULL;
    ErrorCode err = parse_expr(&expr);
    if (err != ERR_OK) {
        return err;
    }
    return finish_expression_statement(expr, out);
}

// 30: <more_statements> -> <statement> <more_statements>
// 31: <more_statements> -> ε
static ErrorCode parse_more_statements(AstNodeList *list) {
    switch (token.type) {
    case T_DEDENT:
        return ERR_OK;

    default: {
        ErrorCode err = add_statement(list);
        if (err != ERR_OK) {
            return err;
        }
        return parse_more_statements(list);
    }
    }
}

// 32: <var_kind> -> KW_VAL
// 33: <var_kind> -> KW_VAR
static ErrorCode parse_var_kind(bool *is_mutable) {
    switch (token.type) {
    case KW_VAL:
        *is_mutable = false;
        return next_token();

    case KW_VAR:
        *is_mutable = true;
        return next_token();

    default:
        return syntax_error("'val' or 'var'");
    }
}

// 34: <statement_end> -> T_SEMICOLON
// 35: <statement_end> -> T_EOL
static ErrorCode parse_statement_end(void) {
    switch (token.type) {
    case T_SEMICOLON:
        return next_token();

    case T_EOL:
        return next_token();

    default:
        return syntax_error("';' or end of line after statement");
    }
}

// 36: <after_identifier> -> T_ASSIGN <expression> <statement_end>
// 37: <after_identifier> -> <expression_rest> <statement_end>
//
// expr = to, co uz precetla precedencni analyza v pravidle 25
// (bud samotne jmeno, nebo cely vyraz, ktery jmenem zacina).
static ErrorCode parse_after_identifier(AstNode *expr, AstNode **out) {
    switch (token.type) {
    case T_ASSIGN: {
        if (expr->kind != NODE_IDENT) {
            ast_free(expr);
            return syntax_error("end of statement, only a variable can be assigned");
        }

        AstNode *node = ast_new(NODE_ASSIGN, expr->line);
        if (node == NULL) {
            ast_free(expr);
            return ERR_INTERNAL;
        }
        node->as.assign.name = expr->as.ident;
        expr->as.ident = NULL;
        ast_free(expr);

        ErrorCode err = next_token();
        if (err == ERR_OK) {
            err = parse_expr(&node->as.assign.value);
        }
        if (err == ERR_OK) {
            err = parse_statement_end();
        }

        if (err != ERR_OK) {
            ast_free(node);
            return err;
        }
        *out = node;
        return ERR_OK;
    }

    default:
        return finish_expression_statement(expr, out);
    }
}

// 38: <return_value> -> <expression>
// 39: <return_value> -> ε
static ErrorCode parse_return_value(AstNode **out) {
    switch (token.type) {
    case T_IDENT:
    case T_INT:
    case T_DOUBLE:
    case T_STRING:
    case T_LPAREN:
    case T_MINUS:
    case T_NOT:
    case KW_TRUE:
    case KW_FALSE:
        return parse_expr(out);

    case T_SEMICOLON:
    case T_EOL:
        *out = NULL;
        return ERR_OK;

    default:
        return syntax_error("return value or end of statement");
    }
}

// ===========================================================================
// Pomocne funkce pro prikazy
// ===========================================================================

// Precte jeden prikaz a prida ho na konec seznamu (pro pravidla 23 a 30).
static ErrorCode add_statement(AstNodeList *list) {
    AstNode *statement = NULL;
    ErrorCode err = parse_statement(&statement);
    if (err == ERR_OK) {
        err = ast_list_push(list, statement);
        if (err != ERR_OK) {
            ast_free(statement);
        }
    }
    return err;
}

// Zabali uz precteny vyraz do uzlu "samostatny vyraz" a zkontroluje konec
// prikazu (pro pravidla 29 a 37).
static ErrorCode finish_expression_statement(AstNode *expr, AstNode **out) {
    AstNode *node = ast_new(NODE_STANDALONE_EXPR, expr->line);
    if (node == NULL) {
        ast_free(expr);
        return ERR_INTERNAL;
    }
    node->as.standalone_expr.expr = expr;

    ErrorCode err = parse_statement_end();
    if (err != ERR_OK) {
        ast_free(node);
        return err;
    }
    *out = node;
    return ERR_OK;
}

ErrorCode parser_run(void) {
    memset(&token, 0, sizeof(token));

    ErrorCode err = scanner_init(&scanner, stdin);
    if (err != ERR_OK) {
        return err;
    }

    // 1) syntakticka analyza: tokeny -> AST
    AstNode *program = NULL;
    err = next_token();
    if (err == ERR_OK) {
        err = parse_program(&program);
    }

    // 2) semanticka analyza: zkontroluje AST a doplni typy
    if (err == ERR_OK) {
        SymTable *table = symtable_create();
        if (table == NULL) {
            err = ERR_INTERNAL;
        } else {
            err = semantic_analyze(program, table);
            // 3) volani generatoru kodu
            if(err == ERR_OK){
                err = Codegen(program);
            }
            symtable_destroy(table);
        }
    }

    ast_free(program);
    free(token.str);
    token.str = NULL;
    scanner_free(&scanner);
    return err;
}
