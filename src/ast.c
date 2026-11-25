#include "ast.h"

#include <stdlib.h>

// starting size of a list, doubled every time it gets full
#define LIST_START_CAPACITY 8

AstNode *ast_new(AstNodeKind kind, int line) {
    AstNode *node = calloc(1, sizeof(AstNode));
    if (node == NULL) {
        return NULL;
    }

    node->kind = kind;
    node->line = line;
    return node;
}

ErrorCode ast_list_push(AstNodeList *list, AstNode *node) {
    if (list->count == list->capacity) {
        size_t new_capacity = list->capacity * 2;
        if (new_capacity == 0) {
            new_capacity = LIST_START_CAPACITY;
        }

        AstNode **new_items = realloc(list->items, new_capacity * sizeof(AstNode *));
        if (new_items == NULL) {
            return ERR_INTERNAL;
        }

        list->items = new_items;
        list->capacity = new_capacity;
    }

    list->items[list->count] = node;
    list->count++;
    return ERR_OK;
}

ErrorCode ast_param_push(AstParamList *list, char *name, AstType type, int line) {
    if (list->count == list->capacity) {
        size_t new_capacity = list->capacity * 2;
        if (new_capacity == 0) {
            new_capacity = LIST_START_CAPACITY;
        }

        AstParam *new_items = realloc(list->items, new_capacity * sizeof(AstParam));
        if (new_items == NULL) {
            return ERR_INTERNAL;
        }

        list->items = new_items;
        list->capacity = new_capacity;
    }

    list->items[list->count].name = name;
    list->items[list->count].type = type;
    list->items[list->count].line = line;
    list->items[list->count].sym = NULL;
    list->count++;
    return ERR_OK;
}

// frees every node in the list and then the array itself
static void free_node_list(AstNodeList *list) {
    for (size_t i = 0; i < list->count; i++) {
        ast_free(list->items[i]);
    }
    free(list->items);
}

void ast_free(AstNode *node) {
    if (node == NULL) {
        return;
    }
    
    switch (node->kind) {
    case NODE_PROGRAM:
        free_node_list(&node->as.program.functions);
        break;

    case NODE_FUNCTION:
        free(node->as.function.name);
        for (size_t i = 0; i < node->as.function.params.count; i++) {
            free(node->as.function.params.items[i].name);
        }
        free(node->as.function.params.items);
        ast_free(node->as.function.body);
        break;

    case NODE_BLOCK:
        free_node_list(&node->as.block.statements);
        break;

    case NODE_VAR_DEF:
        free(node->as.var_def.name);
        ast_free(node->as.var_def.value);
        break;

    case NODE_ASSIGN:
        free(node->as.assign.name);
        ast_free(node->as.assign.value);
        break;

    case NODE_RETURN:
        ast_free(node->as.return_stmt.value);
        break;

    case NODE_WHILE:
        ast_free(node->as.while_stmt.condition);
        ast_free(node->as.while_stmt.body);
        break;

    case NODE_IF:
        ast_free(node->as.if_stmt.condition);
        ast_free(node->as.if_stmt.then_block);
        ast_free(node->as.if_stmt.else_block);
        break;

    case NODE_STANDALONE_EXPR:
        ast_free(node->as.standalone_expr.expr);
        break;

    case NODE_INT_LITERAL:
    case NODE_DOUBLE_LITERAL:
    case NODE_BOOL_LITERAL:
    case NODE_UNIT_LITERAL:
        break;

    case NODE_STRING_LITERAL:
        free(node->as.string_value);
        break;

    case NODE_IDENT:
        free(node->as.ident);
        break;

    case NODE_UNARY_OPERATION:
        ast_free(node->as.unary.operand);
        break;

    case NODE_BIN_OPERATION:
        ast_free(node->as.binary.left);
        ast_free(node->as.binary.right);
        break;

    case NODE_FUNCTION_CALL:
        free(node->as.call.name);
        free_node_list(&node->as.call.args);
        break;
    }

    free(node);
}

static const char *type_name(AstType type) {
    switch (type) {
    case TYPE_NONE:
        return "?";
    case TYPE_INT:
        return "Int";
    case TYPE_DOUBLE:
        return "Double";
    case TYPE_STRING:
        return "String";
    case TYPE_UNIT:
        return "Unit";
    case TYPE_BOOL:
        return "Boolean";
    }
    return "?";
}

static const char *bin_op_name(AstBinaryOp op) {
    switch (op) {
    case BIN_ADD:
        return "+";
    case BIN_SUB:
        return "-";
    case BIN_MUL:
        return "*";
    case BIN_DIV:
        return "/";
    case BIN_LT:
        return "<";
    case BIN_LE:
        return "<=";
    case BIN_GT:
        return ">";
    case BIN_GE:
        return ">=";
    case BIN_EQ:
        return "==";
    case BIN_NE:
        return "!=";
    case BIN_AND:
        return "&&";
    case BIN_OR:
        return "||";
    }
    return "?";
}

static void print_node_list(const AstNodeList *list, FILE *out, int depth) {
    for (size_t i = 0; i < list->count; i++) {
        ast_print(list->items[i], out, depth);
    }
}

void ast_print(const AstNode *node, FILE *out, int depth) {
    if (node == NULL) {
        return;
    }

    for (int i = 0; i < depth; i++) {
        fprintf(out, "  ");
    }

    switch (node->kind) {
    case NODE_PROGRAM:
        fprintf(out, "PROGRAM\n");
        print_node_list(&node->as.program.functions, out, depth + 1);
        break;

    case NODE_FUNCTION:
        fprintf(out, "FUNCTION %s : %s%s\n", node->as.function.name,
                type_name(node->as.function.return_type),
                node->as.function.is_main ? " (@main)" : "");
        for (size_t i = 0; i < node->as.function.params.count; i++) {
            for (int j = 0; j < depth + 1; j++) {
                fprintf(out, "  ");
            }
            fprintf(out, "PARAM %s : %s\n", node->as.function.params.items[i].name,
                    type_name(node->as.function.params.items[i].type));
        }
        ast_print(node->as.function.body, out, depth + 1);
        break;

    case NODE_BLOCK:
        fprintf(out, "BLOCK\n");
        print_node_list(&node->as.block.statements, out, depth + 1);
        break;

    case NODE_VAR_DEF:
        fprintf(out, "VAR_DEF %s %s : %s\n", node->as.var_def.is_mutable ? "var" : "val",
                node->as.var_def.name, type_name(node->as.var_def.declared_type));
        ast_print(node->as.var_def.value, out, depth + 1);
        break;

    case NODE_ASSIGN:
        fprintf(out, "ASSIGN %s\n", node->as.assign.name);
        ast_print(node->as.assign.value, out, depth + 1);
        break;

    case NODE_RETURN:
        fprintf(out, "RETURN\n");
        ast_print(node->as.return_stmt.value, out, depth + 1);
        break;

    case NODE_WHILE:
        fprintf(out, "WHILE\n");
        ast_print(node->as.while_stmt.condition, out, depth + 1);
        ast_print(node->as.while_stmt.body, out, depth + 1);
        break;

    case NODE_IF:
        fprintf(out, "IF\n");
        ast_print(node->as.if_stmt.condition, out, depth + 1);
        ast_print(node->as.if_stmt.then_block, out, depth + 1);
        ast_print(node->as.if_stmt.else_block, out, depth + 1);
        break;

    case NODE_STANDALONE_EXPR:
        fprintf(out, "STANDALONE_EXPR\n");
        ast_print(node->as.standalone_expr.expr, out, depth + 1);
        break;

    case NODE_INT_LITERAL:
        fprintf(out, "INT %lld\n", node->as.int_value);
        break;

    case NODE_DOUBLE_LITERAL:
        fprintf(out, "DOUBLE %g\n", node->as.double_value);
        break;

    case NODE_STRING_LITERAL:
        fprintf(out, "STRING \"%s\"\n", node->as.string_value);
        break;

    case NODE_BOOL_LITERAL:
        fprintf(out, "BOOL %s\n", node->as.int_value ? "true" : "false");
        break;

    case NODE_UNIT_LITERAL:
        fprintf(out, "UNIT ()\n");
        break;

    case NODE_IDENT:
        fprintf(out, "IDENT %s\n", node->as.ident);
        break;

    case NODE_UNARY_OPERATION:
        fprintf(out, "UNARY %s\n", node->as.unary.op == UNARY_NOT ? "!" : "-");
        ast_print(node->as.unary.operand, out, depth + 1);
        break;

    case NODE_BIN_OPERATION:
        fprintf(out, "BINARY %s\n", bin_op_name(node->as.binary.op));
        ast_print(node->as.binary.left, out, depth + 1);
        ast_print(node->as.binary.right, out, depth + 1);
        break;

    case NODE_FUNCTION_CALL:
        fprintf(out, "CALL %s\n", node->as.call.name);
        print_node_list(&node->as.call.args, out, depth + 1);
        break;
    }
}
