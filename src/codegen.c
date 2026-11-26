#include "codegen.h"
#include "ast.h"
#include "error.h"
#include "symtable.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>

static int label_counter = 0; 
static int var_counter = 0;
static bool in_main_fc = false;
static AstNode *current_func = NULL;

typedef struct VarMap{
    const char *var_name;
    int var_id;
    int scope_level;
    struct VarMap *next;
}VarMap;

static VarMap *var_map_head = NULL;
static int current_scope_level = 0;

static void scope_enter() {
    current_scope_level++;
}

static void scope_exit() {
    while(var_map_head != NULL && var_map_head->scope_level == current_scope_level) {
        VarMap *temp = var_map_head;
        var_map_head = var_map_head->next;
        free(temp);
    }
    current_scope_level--;
}

static void scope_reset(){
    while(var_map_head != NULL) {
        VarMap *temp = var_map_head;
        var_map_head = var_map_head->next;
        free(temp);
    }
    current_scope_level = 0;
}

static int scope_add_var(const char *var_name) {
    VarMap *new_var = malloc(sizeof(VarMap));
    if(new_var == NULL) {
        return -1; // zlyhala alokacia pamate
    }
    new_var->var_name = var_name;
    new_var->var_id = var_counter++;
    new_var->scope_level = current_scope_level;
    new_var->next = var_map_head;
    var_map_head = new_var;
    return new_var->var_id;
}

static int scope_lookup_var(const char *var_name) {
    for(VarMap *current = var_map_head; current != NULL; current = current->next) {
        if(strcmp(current->var_name, var_name) == 0) {            
            return current->var_id;
        }
    }
    return -1; // premenna sa nenasla
}

static void print_lf_var(const char *var_name){
    int var_id = scope_lookup_var(var_name);
    if(var_id >= 0)
    {
        printf("LF@%s$%d\n", var_name, var_id);
    } else {
        printf("LF@%s\n", var_name);
    }    
}

static ErrorCode collect_defvars_rec(AstNode *node, int *local_counter)
{   
    if(node == NULL)
    {
        return ERR_OK;
    }

    ErrorCode err = ERR_OK;

    switch(node->kind){
        case NODE_VAR_DEF:
            printf("DEFVAR LF@%s$%d\n",node->as.var_def.name, (*local_counter)++);
            break;
        case NODE_BLOCK:
            for(size_t i = 0; i < node->as.block.statements.count; i++){
                err = collect_defvars_rec(node->as.block.statements.items[i], local_counter);
                if(err != ERR_OK){
                    return err;
                }
            }
            break;
        case NODE_IF:
            err = collect_defvars_rec(node->as.if_stmt.then_block, local_counter);
            if(err != ERR_OK){
                return err;
            }
            err = collect_defvars_rec(node->as.if_stmt.else_block, local_counter);
            if(err != ERR_OK){
                return err;
            }
            break;
        case NODE_WHILE:
            err = collect_defvars_rec(node->as.while_stmt.body, local_counter);
            if(err != ERR_OK){
                return err;
            }
            break;
        default:
            break;
    }

    return ERR_OK;
}

static void print_string(const char *str){
    printf("PUSHS string@");
    if(str == NULL){        
        return;
    }

    for(size_t i = 0; str[i] != '\0'; i++){
        char c = str[i];
        if(c <= 32 || c == 35 || c == 92){
            printf("\\%03d",c);
        } else {
            printf("%c",c);
        }
    }
    printf("\n");
}


// && a || sa vyhodnocuju zkratovo: ked lavy operand rozhodne vysledok,
// pravy sa vobec nevyhodnoti
static ErrorCode gen_short_circuit(AstNode *node){
    int id = label_counter++;
    const char *decides = node->as.binary.op == BIN_AND ? "false" : "true";

    ErrorCode err = Codegen_expr(node->as.binary.left);
    if(err != ERR_OK){
        return err;
    }
    printf("PUSHS bool@%s\n", decides);
    printf("JUMPIFEQS $logic_short_%d\n", id);

    err = Codegen_expr(node->as.binary.right);
    if(err != ERR_OK){
        return err;
    }
    printf("JUMP $logic_end_%d\n", id);
    printf("LABEL $logic_short_%d\n", id);
    printf("PUSHS bool@%s\n", decides);
    printf("LABEL $logic_end_%d\n", id);
    return ERR_OK;
}

ErrorCode Codegen_expr(AstNode *node){
    if(node == NULL){
        return ERR_INTERNAL;
    }
     
    ErrorCode err = ERR_OK;    

    switch(node->kind){
        case NODE_INT_LITERAL:
            printf("PUSHS int@%lld\n",(long long)node->as.int_value);
            break;
        case NODE_DOUBLE_LITERAL:
            printf("PUSHS float@%a\n",node->as.double_value);
            break;
        case NODE_STRING_LITERAL:
            print_string(node->as.string_value);
            break;
        case NODE_BOOL_LITERAL:
            printf("PUSHS bool@%s\n", node->as.int_value ? "true" : "false");
            break;
        case NODE_UNIT_LITERAL:
            printf("PUSHS nil@nil\n");            
            break;
        case NODE_IDENT:
            printf("PUSHS ");
            print_lf_var(node->as.ident);            
            break;
        case NODE_UNARY_OPERATION:            
            if(node->as.unary.op == UNARY_NOT){
                err = Codegen_expr(node->as.unary.operand);
                if (err != ERR_OK) return err;
                printf("NOTS\n");
                break;
            }
            if(node->as.unary.operand->value_type == TYPE_DOUBLE){
                printf("PUSHS float@0x0p+0\n");
            }else{
                printf("PUSHS int@0\n");
            }
            err = Codegen_expr(node->as.unary.operand);
            if (err != ERR_OK) return err;
            printf("SUBS\n");
            break;
        case NODE_BIN_OPERATION:{
            AstType left_type = node->as.binary.left->value_type;
            AstType right_type = node->as.binary.right->value_type;

            if(node->as.binary.op == BIN_AND || node->as.binary.op == BIN_OR){
                return gen_short_circuit(node);
            }
                        
            err = Codegen_expr(node->as.binary.left);
            if(err != ERR_OK){
                return err;
            }
            if(left_type == TYPE_INT && right_type == TYPE_DOUBLE){
                printf("INT2FLOATS\n");
            }

            err = Codegen_expr(node->as.binary.right);
            if(err != ERR_OK){
                return err;
            }
            if(left_type == TYPE_DOUBLE && right_type == TYPE_INT){
                printf("INT2FLOATS\n");
            }

            switch(node->as.binary.op){
                case BIN_ADD:
                    if(left_type == TYPE_STRING && right_type == TYPE_STRING){
                        printf("POPS GF@$tmp2\n");
                        printf("POPS GF@$tmp1\n");
                        printf("CONCAT GF@$tmp1 GF@$tmp1 GF@$tmp2\n");
                        printf("PUSHS GF@$tmp1\n");                    
                    } else {
                        printf("ADDS\n");
                    }
                    break;
                case BIN_SUB:
                    printf("SUBS\n");
                    break;
                case BIN_MUL:
                    printf("MULS\n");
                    break;
                case BIN_DIV:
                    if(left_type == TYPE_INT && right_type == TYPE_INT){
                        printf("IDIVS\n");
                    } else {
                        printf("DIVS\n");
                    }
                    break;
                case BIN_LT:
                    printf("LTS\n");
                    break;
                case BIN_LE:
                    printf("GTS\n");
                    printf("NOTS\n");
                    break;
                case BIN_GT:
                    printf("GTS\n");
                    break;
                case BIN_GE:
                    printf("LTS\n");
                    printf("NOTS\n");
                    break;
                case BIN_EQ:
                    printf("EQS\n");
                    break;
                case BIN_NE:
                    printf("EQS\n");
                    printf("NOTS\n");
                    break;
                default:
                    return ERR_INTERNAL;                                      
            }        
            break;
        }
        case NODE_FUNCTION_CALL:{
            for(size_t i = 0; i < node->as.call.args.count; i++){
                AstNode *arg = node->as.call.args.items[i];
                err = Codegen_expr(arg);
                if(err != ERR_OK){
                    return err;
                }                
                if(node->sym->as.func.param_types[i] == TYPE_DOUBLE && arg->value_type == TYPE_INT){
                    printf("INT2FLOATS\n");
                }
            }

            printf("CREATEFRAME\n");
            for (size_t i = node->as.call.args.count; i >0; i--){
                int idx = i-1;
                printf("DEFVAR TF@%%param_%d\n", idx);
                printf("POPS TF@%%param_%d\n", idx);
            }                        

            printf("CALL $%s\n", node->as.call.name);
            break;            
        }
        default:
            return ERR_INTERNAL;            
    }
    return ERR_OK;
}

ErrorCode gen_stmt(AstNode *node){
    if(node == NULL){
        return ERR_INTERNAL;
    }

    ErrorCode err = ERR_OK;

    switch(node->kind){
        case NODE_VAR_DEF: {
            err = Codegen_expr(node->as.var_def.value);
            if(err != ERR_OK){
                return err;
            }

            AstType target_type;
            if(node->sym != NULL){
               target_type = node->sym->as.var.type;
            }else{
                target_type = node->as.var_def.declared_type;
            }

            if (target_type == TYPE_DOUBLE && node->as.var_def.value->value_type == TYPE_INT){
                printf("INT2FLOATS\n");
            }

            int id = scope_add_var(node->as.var_def.name);
            if(id < 0){
                return ERR_INTERNAL;
            }

            printf("POPS LF@%s$%d\n", node->as.var_def.name, id);
            break;
        }    
        case NODE_ASSIGN: {
            err = Codegen_expr(node->as.assign.value);
            if(err != ERR_OK){
                return err;
            }

            if(node->sym != NULL && node->sym->as.var.type == TYPE_DOUBLE && node->as.assign.value->value_type == TYPE_INT){
                printf("INT2FLOATS\n");
            }

            printf("POPS ");
            print_lf_var(node->as.assign.name);            
            break;
        }
        case NODE_BLOCK: {
            scope_enter();
            for(size_t i = 0; i < node->as.block.statements.count; i++){
                err = gen_stmt(node->as.block.statements.items[i]);
                if(err != ERR_OK){
                    scope_exit();
                    return err;
                }
            }
            scope_exit();
            break;
        }
        case NODE_IF:
        {
            int id = label_counter++;
            err = Codegen_expr(node->as.if_stmt.condition);
            if(err != ERR_OK){
                return err;
            }

            printf("PUSHS bool@false\n");
            printf("JUMPIFEQS $else_%d\n",id);

            scope_enter();
            err = gen_stmt(node->as.if_stmt.then_block);
            scope_exit();
            if(err != ERR_OK){
                return err;
            }

            printf("JUMP $endif_%d\n",id);
            printf("LABEL $else_%d\n",id);

            if(node->as.if_stmt.else_block != NULL)
            {
                scope_enter();
                err = gen_stmt(node->as.if_stmt.else_block);
                scope_exit();
                if(err != ERR_OK){
                    return err;
                }
            }

            printf("LABEL $endif_%d\n",id);
            break;
        }
        case NODE_WHILE:
        {
            int id = label_counter++;
            printf("LABEL $while_start_%d\n",id);
            err = Codegen_expr(node->as.while_stmt.condition);
            if(err != ERR_OK){
                return err;
            }

            printf("PUSHS bool@false\n");
            printf("JUMPIFEQS $while_end_%d\n",id);

            scope_enter();
            err = gen_stmt(node->as.while_stmt.body);
            scope_exit();
            if(err != ERR_OK){
                return err;
            }

            printf("JUMP $while_start_%d\n",id);
            printf("LABEL $while_end_%d\n",id);
            break;
        }
        case NODE_STANDALONE_EXPR:
        {
            err = Codegen_expr(node->as.standalone_expr.expr);
            if(err != ERR_OK){
                return err;
            }
            printf("POPS GF@$discard\n");
            break;
        }
        case NODE_RETURN:
        {
            if(node->as.return_stmt.value != NULL){
                err = Codegen_expr(node->as.return_stmt.value);
                if (err != ERR_OK){
                    return err;
                }                
                
                AstType ret_type = TYPE_NONE;
                if(current_func != NULL){                    
                    if(current_func->sym !=NULL){
                        ret_type = current_func->sym->as.func.return_type;
                    }else{
                        ret_type = current_func->as.function.return_type;
                    }
                }

                if(ret_type == TYPE_DOUBLE && node->as.return_stmt.value->value_type == TYPE_INT){
                    printf("INT2FLOATS\n");
                }

            }else{
                printf("PUSHS nil@nil\n");
            }

            printf("POPFRAME \n");
            if(in_main_fc){
                printf("EXIT int@0\n");
            }else{
                printf("RETURN\n");
            }
            break;
        }
        default:{
            err = Codegen_expr(node);
            if(err != ERR_OK){
                return err;
            }
            printf("POPS GF@$discard\n");
            break;
        }   
    }
    return ERR_OK;
}

static ErrorCode gen_function(AstNode *fce_node){
    if(fce_node == NULL || fce_node->kind != NODE_FUNCTION){
        return ERR_INTERNAL;
    }
    current_func = fce_node;

    var_counter = 0;
    scope_reset();
    in_main_fc = fce_node->as.function.is_main;

    if(in_main_fc){
        printf("LABEL $$main\n");
        printf("CREATEFRAME\n");
    }else{
        printf("LABEL $%s\n",fce_node->as.function.name);
    }
    printf("PUSHFRAME\n");


    for (size_t i = 0; i < fce_node->as.function.params.count; i++){
        const char *param_name =  fce_node->as.function.params.items[i].name;
        int id = scope_add_var(param_name);
        if (id<0){
            scope_reset();
            return ERR_INTERNAL;
        }

        printf("DEFVAR LF@%s$%d\n",param_name,id);
        printf("MOVE LF@%s$%d LF@%%param_%zu\n",param_name,id,i);        
    }

    int defvar_counter = var_counter;
    ErrorCode err = collect_defvars_rec(fce_node->as.function.body, &defvar_counter);
    if (err != ERR_OK){
        scope_reset();
        return err;
    }

    AstNode *body = fce_node->as.function.body;
    AstType return_type = fce_node->as.function.return_type;
    bool has_implicit_return = false;

    if (return_type != TYPE_UNIT){
        if (body->kind != NODE_BLOCK){
            err = Codegen_expr(body);
            if (err == ERR_OK && return_type == TYPE_DOUBLE && body->value_type == TYPE_INT){
                printf("INT2FLOATS\n");
            }
            has_implicit_return = true;
        }else if (body->as.block.statements.count > 0){
            AstNodeList *stmts = &body->as.block.statements;            
            AstNode *last = stmts->items[stmts->count-1];

            if (last->kind == NODE_STANDALONE_EXPR){
                scope_enter();
                for (size_t i = 0; i < stmts->count - 1; i++){
                    err = gen_stmt(stmts->items[i]);
                    if(err != ERR_OK){
                        scope_exit();
                        scope_reset();
                        return err;
                    }
                }
                
                AstNode *expr = last->as.standalone_expr.expr;
                err = Codegen_expr(expr);
                if(err == ERR_OK && return_type == TYPE_DOUBLE && expr->value_type == TYPE_INT){
                    printf("INT2FLOATS\n");
                }
                scope_exit();
                has_implicit_return = true;
            }
        }
    }
    
    if(!has_implicit_return){
        err = gen_stmt(body);
    }

    scope_reset();
    if(err != ERR_OK){
        return err;
    }
    
    if(!has_implicit_return){
        printf("PUSHS nil@nil\n");
    }
    printf("POPFRAME\n");
    if(fce_node->as.function.is_main){
        printf("EXIT int@0\n");
    }else{
        printf("RETURN\n");
    }

    return ERR_OK;
}

static void gen_buildin()
{
    // 1.print(value: Any) : Unit
    printf("\nLABEL $print\n");
    printf("PUSHFRAME\n");
    printf("DEFVAR LF@type\n");
    printf("TYPE LF@type LF@%%param_0\n");
    printf("JUMPIFEQ $print_unit LF@type string@nil\n");
    printf("WRITE LF@%%param_0\n");
    printf("JUMP $print_end\n");
    printf("LABEL $print_unit\n");
    printf("WRITE string@()\n");
    printf("LABEL $print_end\n");
    printf("PUSHS nil@nil\n");
    printf("POPFRAME\n");
    printf("RETURN\n");

    // 2.readLine(): String
    printf("\nLABEL $readLine\n");
    printf("PUSHFRAME\n");
    printf("DEFVAR LF@res\n");
    printf("READ LF@res string\n");
    printf("PUSHS LF@res\n");
    printf("POPFRAME\n");
    printf("RETURN\n");

    // 3. readInt(): Int
    printf("\nLABEL $readInt\n");
    printf("PUSHFRAME\n");
    printf("DEFVAR LF@res\n");
    printf("DEFVAR LF@type\n");
    printf("READ LF@res int\n");
    printf("TYPE LF@type LF@res\n");
    printf("JUMPIFNEQ $readInt_ok LF@type string@nil\n");
    printf("MOVE LF@res int@0\n");
    printf("LABEL $readInt_ok\n");
    printf("PUSHS LF@res\n");
    printf("POPFRAME\n");
    printf("RETURN\n");

    // 4. readDouble(): Double
    printf("\nLABEL $readDouble\n");
    printf("PUSHFRAME\n");
    printf("DEFVAR LF@res\n");
    printf("DEFVAR LF@type\n");
    printf("READ LF@res float\n");
    printf("TYPE LF@type LF@res\n");
    printf("JUMPIFNEQ $readDouble_ok LF@type string@nil\n");
    printf("MOVE LF@res float@0x0p+0\n");
    printf("LABEL $readDouble_ok\n");
    printf("PUSHS LF@res\n");
    printf("POPFRAME\n");
    printf("RETURN\n");
    
    // readBoolean(): Boolean
    printf("\nLABEL $readBoolean\n");
    printf("PUSHFRAME\n");
    printf("DEFVAR LF@res\n");
    printf("DEFVAR LF@type\n");
    printf("READ LF@res bool\n");
    printf("TYPE LF@type LF@res\n");
    printf("JUMPIFNEQ $readBoolean_ok LF@type string@nil\n");
    printf("MOVE LF@res bool@false\n");
    printf("LABEL $readBoolean_ok\n");
    printf("PUSHS LF@res\n");
    printf("POPFRAME\n");
    printf("RETURN\n");

    // 5.toStr(Vale: Any): String
    printf("\nLABEL $toStr\n");
    printf("PUSHFRAME\n");
    printf("DEFVAR LF@type\n");
    printf("DEFVAR LF@res\n");
    printf("TYPE LF@type LF@%%param_0\n");
    printf("JUMPIFEQ $toStr_unit LF@type string@nil\n");
    printf("JUMPIFEQ $toStr_int LF@type string@int\n");
    printf("JUMPIFEQ $toStr_float LF@type string@float\n");
    printf("JUMPIFEQ $toStr_string LF@type string@string\n");
    printf("JUMPIFEQ $toStr_bool LF@type string@bool\n");
    printf("LABEL $toStr_unit\n");
    printf("MOVE LF@res string@()\n");
    printf("JUMP $toStr_end\n");    
    printf("LABEL $toStr_int\n");
    printf("INT2STR LF@res LF@%%param_0\n");
    printf("JUMP $toStr_end\n");
    printf("LABEL $toStr_float\n");
    printf("FLOAT2STR LF@res LF@%%param_0\n");
    printf("JUMP $toStr_end\n");
    printf("LABEL $toStr_string\n");
    printf("MOVE LF@res LF@%%param_0\n");
    printf("JUMP $toStr_end\n");
    printf("LABEL $toStr_bool\n");
    printf("JUMPIFEQ $toStr_true LF@%%param_0 bool@true\n");
    printf("MOVE LF@res string@false\n");
    printf("JUMP $toStr_end\n");
    printf("LABEL $toStr_true\n");
    printf("MOVE LF@res string@true\n");
    printf("LABEL $toStr_end\n");
    printf("PUSHS LF@res\n");
    printf("POPFRAME\n");
    printf("RETURN\n");

    // 6.toInt(value: Double): Int
    printf("\nLABEL $toInt\n");
    printf("PUSHFRAME\n");
    printf("DEFVAR LF@res\n");
    printf("FLOAT2INT LF@res LF@%%param_0\n");
    printf("PUSHS LF@res\n");
    printf("POPFRAME\n");
    printf("RETURN\n");

    // 7.strLength(vaule: String): Int
    printf("\nLABEL $strLength\n");
    printf("PUSHFRAME\n");
    printf("DEFVAR LF@res\n");
    printf("STRLEN LF@res LF@%%param_0\n");
    printf("PUSHS LF@res\n");
    printf("POPFRAME\n");
    printf("RETURN\n");

    // 8.subSr(value: String, start: Int, end:Int): String    
    printf("\nLABEL $subStr\n");
    printf("PUSHFRAME\n");
    printf("DEFVAR LF@len\n");
    printf("DEFVAR LF@cond\n");
    printf("DEFVAR LF@res\n");
    printf("DEFVAR LF@ch\n");
    printf("DEFVAR LF@idx\n");
    printf("STRLEN LF@len LF@%%param_0\n");
    printf("LT LF@cond LF@%%param_1 int@0\n");
    printf("JUMPIFEQ $substr_err LF@cond bool@true\n");
    printf("LT LF@cond LF@%%param_2 int@0\n");
    printf("JUMPIFEQ $substr_err LF@cond bool@true\n");
    printf("GT LF@cond LF@%%param_1 LF@%%param_2\n");
    printf("JUMPIFEQ $substr_err LF@cond bool@true\n");
    printf("LT LF@cond LF@%%param_1 LF@len\n");
    printf("JUMPIFEQ $substr_err LF@cond bool@false\n");
    printf("GT LF@cond LF@%%param_2 LF@len\n");
    printf("JUMPIFEQ $substr_err LF@cond bool@true\n");
    printf("MOVE LF@res string@\n");
    printf("MOVE LF@idx LF@%%param_1\n");
    printf("LABEL $substr_loop\n");
    printf("LT LF@cond LF@idx LF@%%param_2\n");
    printf("JUMPIFEQ $substr_ok LF@cond bool@false\n");
    printf("GETCHAR LF@ch LF@%%param_0 LF@idx\n");
    printf("CONCAT LF@res LF@res LF@ch\n");
    printf("ADD LF@idx LF@idx int@1\n");
    printf("JUMP $substr_loop\n");
    printf("LABEL $substr_err\n");
    printf("EXIT int@40\n");
    printf("LABEL $substr_ok\n");
    printf("PUSHS LF@res\n");
    printf("POPFRAME\n");
    printf("RETURN\n");

    // 9.ord(value: String, index: Int):Int
    printf("\nLABEL $ord\n");
    printf("PUSHFRAME\n");
    printf("DEFVAR LF@len\n");
    printf("DEFVAR LF@cond\n");
    printf("DEFVAR LF@res\n");
    printf("STRLEN LF@len LF@%%param_0\n");
    printf("LT LF@cond LF@%%param_1 int@0\n");
    printf("JUMPIFEQ $ord_out LF@cond bool@true\n");
    printf("LT LF@cond LF@%%param_1 LF@len\n");
    printf("JUMPIFEQ $ord_out LF@cond bool@false\n");
    printf("STRI2INT LF@res LF@%%param_0 LF@%%param_1\n");
    printf("JUMP $ord_end\n");
    printf("LABEL $ord_out\n");
    printf("MOVE LF@res int@-1\n");
    printf("LABEL $ord_end\n");
    printf("PUSHS LF@res\n");
    printf("POPFRAME\n");
    printf("RETURN\n");

    // 10. chr(code: Int): String
    printf("\nLABEL $chr\n");
    printf("PUSHFRAME\n");
    printf("DEFVAR LF@res\n");
    printf("INT2CHAR LF@res LF@%%param_0\n");
    printf("PUSHS LF@res\n");
    printf("POPFRAME\n");
    printf("RETURN\n");
}


ErrorCode Codegen(AstNode * program_ast){
    if(program_ast == NULL || program_ast->kind != NODE_PROGRAM){
        return ERR_INTERNAL;
    }
    
    var_counter = 0; 
    scope_reset();

    printf(".IFJcode26\n");
    printf("DEFVAR GF@$discard\n");
    printf("DEFVAR GF@$tmp1\n");
    printf("DEFVAR GF@$tmp2\n");
    printf("JUMP $$main\n\n");
    
    for (size_t i = 0; i < program_ast->as.program.functions.count; i++){
        ErrorCode err = gen_function(program_ast->as.program.functions.items[i]);
        if(err != ERR_OK){
            scope_reset();
            return err;
        }    
    }
    gen_buildin();       
    return ERR_OK;
}