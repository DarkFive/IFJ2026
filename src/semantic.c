#include "semantic.h"

#include <stdlib.h>

// najvacsi pocet parametrov vstavanej funkcie
#define BUILTIN_MAX_PARAMS 3

// TYPE_NONE v params znamena zastupny typ Any
typedef struct {
    const char *name;
    AstType return_type;
    size_t param_count;
    AstType params[BUILTIN_MAX_PARAMS];
} Builtin;

static const Builtin BUILTINS[] = {
    {"print", TYPE_UNIT, 1, {TYPE_NONE}},
    {"readLine", TYPE_STRING, 0, {TYPE_NONE}},
    {"readInt", TYPE_INT, 0, {TYPE_NONE}},
    {"readDouble", TYPE_DOUBLE, 0, {TYPE_NONE}},
    {"readBoolean", TYPE_BOOL, 0, {TYPE_NONE}},
    {"toStr", TYPE_STRING, 1, {TYPE_NONE}},
    {"toInt", TYPE_INT, 1, {TYPE_DOUBLE}},
    {"strLength", TYPE_INT, 1, {TYPE_STRING}},
    {"subStr", TYPE_STRING, 3, {TYPE_STRING, TYPE_INT, TYPE_INT}},
    {"ord", TYPE_INT, 2, {TYPE_STRING, TYPE_INT}},
    {"chr", TYPE_STRING, 1, {TYPE_INT}},
};

#define BUILTIN_COUNT (sizeof(BUILTINS) / sizeof(BUILTINS[0]))

// alokuje pole typov parametrov, pri nule parametrov ostane NULL
static ErrorCode alloc_param_types(Symbol *func, size_t count) {
    func->as.func.param_count = count;
    if (count == 0) {
        return ERR_OK;
    }

    func->as.func.param_types = malloc(count * sizeof(AstType));
    if (func->as.func.param_types == NULL) {
        return ERR_INTERNAL;
    }
    return ERR_OK;
}

static ErrorCode add_builtins(SymTable *t) {
    for (size_t i = 0; i < BUILTIN_COUNT; i++) {
        const Builtin *builtin = &BUILTINS[i];

        Symbol *func;
        ErrorCode err = symtable_add_function(t, builtin->name, 0, &func);
        if (err != ERR_OK) {
            return err;
        }

        func->as.func.is_builtin = true;
        func->as.func.return_type = builtin->return_type;
        func->as.func.state = FUNC_DONE;

        err = alloc_param_types(func, builtin->param_count);
        if (err != ERR_OK) {
            return err;
        }
        for (size_t j = 0; j < builtin->param_count; j++) {
            func->as.func.param_types[j] = builtin->params[j];
        }
    }
    return ERR_OK;
}

// prvy prechod: vlozi signatury vsetkych funkcii, aby sa dali volat aj pred
// ich definiciou, a skontroluje funkciu @main
static ErrorCode declare_functions(SymTable *t, AstNode *program, AstNode **main_out) {
    AstNodeList *functions = &program->as.program.functions;
    AstNode *main_decl = NULL;

    for (size_t i = 0; i < functions->count; i++) {
        AstNode *decl = functions->items[i];

        Symbol *func;
        ErrorCode err = symtable_add_function(t, decl->as.function.name, decl->line, &func);
        if (err == ERR_REDEF) {
            error_report(ERR_REDEF, decl->line, "funkcia '%s' uz je definovana", decl->as.function.name);
            return ERR_REDEF;
        }
        if (err != ERR_OK) {
            return err;
        }

        AstParamList *params = &decl->as.function.params;
        err = alloc_param_types(func, params->count);
        if (err != ERR_OK) {
            return err;
        }
        for (size_t j = 0; j < params->count; j++) {
            func->as.func.param_types[j] = params->items[j].type;
        }

        func->as.func.return_type = decl->as.function.return_type;
        func->as.func.decl = decl;
        decl->sym = func;

        if (!decl->as.function.is_main) {
            continue;
        }
        if (main_decl != NULL) {
            error_report(ERR_REDEF, decl->line, "viac ako jedna funkcia s anotaciou @main");
            return ERR_REDEF;
        }
        if (params->count > 0) {
            error_report(ERR_ARGS, decl->line, "funkcia @main nesmie mat parametre");
            return ERR_ARGS;
        }
        AstType return_type = decl->as.function.return_type;
        if (return_type != TYPE_NONE && return_type != TYPE_UNIT) {
            error_report(ERR_TYPE, decl->line, "funkcia @main musi mat navratovy typ Unit");
            return ERR_TYPE;
        }
        main_decl = decl;
    }

    if (main_decl == NULL) {
        error_report(ERR_UNDEF, 0, "chyba funkcia s anotaciou @main");
        return ERR_UNDEF;
    }

    *main_out = main_decl;
    return ERR_OK;
}

// stav analyzy jednej funkcie
typedef struct {
    SymTable *t;
    Symbol *func;
} Context;

static ErrorCode analyze_function(SymTable *t, Symbol *func);
static ErrorCode analyze_expr(Context *ctx, AstNode *node);
static ErrorCode analyze_block(Context *ctx, AstNode *block);

static bool is_numeric(AstType type) {
    return type == TYPE_INT || type == TYPE_DOUBLE;
}

// da sa hodnota typu from pouzit tam, kde sa ocakava typ to
static bool is_compatible(AstType to, AstType from) {
    return to == from || (to == TYPE_DOUBLE && from == TYPE_INT);
}

// vyraz, ktoreho hodnota sa uklada alebo priraduje, s BOOLTHEN aj pravdivostna
static ErrorCode analyze_value(Context *ctx, AstNode *node) {
    return analyze_expr(ctx, node);
}

static ErrorCode analyze_ident(Context *ctx, AstNode *node) {
    Symbol *var = symtable_find_variable(ctx->t, node->as.ident);
    if (var == NULL) {
        error_report(ERR_UNDEF, node->line, "premenna '%s' nie je definovana", node->as.ident);
        return ERR_UNDEF;
    }

    node->sym = var;
    node->value_type = var->as.var.type;
    return ERR_OK;
}

static ErrorCode analyze_unary(Context *ctx, AstNode *node) {
    AstNode *operand = node->as.unary.operand;
    ErrorCode err = analyze_expr(ctx, operand);
    if (err != ERR_OK) {
        return err;
    }

    if (node->as.unary.op == UNARY_NOT) {
        if (operand->value_type != TYPE_BOOL) {
            error_report(ERR_TYPE, node->line, "operator ! sa da pouzit len na typ Boolean");
            return ERR_TYPE;
        }
    } else if (!is_numeric(operand->value_type)) {
        error_report(ERR_TYPE, node->line, "unarny minus sa da pouzit len na cislo");
        return ERR_TYPE;
    }
    node->value_type = operand->value_type;
    return ERR_OK;
}

static ErrorCode analyze_binary(Context *ctx, AstNode *node) {
    ErrorCode err = analyze_expr(ctx, node->as.binary.left);
    if (err != ERR_OK) {
        return err;
    }
    err = analyze_expr(ctx, node->as.binary.right);
    if (err != ERR_OK) {
        return err;
    }

    AstType left = node->as.binary.left->value_type;
    AstType right = node->as.binary.right->value_type;
    bool numeric = is_numeric(left) && is_numeric(right);
    bool strings = left == TYPE_STRING && right == TYPE_STRING;
    AstType arithmetic = (left == TYPE_DOUBLE || right == TYPE_DOUBLE) ? TYPE_DOUBLE : TYPE_INT;
    AstType result = TYPE_NONE;

    switch (node->as.binary.op) {
    case BIN_ADD:
        if (strings) {
            result = TYPE_STRING;
        } else if (numeric) {
            result = arithmetic;
        }
        break;

    case BIN_SUB:
    case BIN_MUL:
    case BIN_DIV:
        if (numeric) {
            result = arithmetic;
        }
        break;

    case BIN_LT:
    case BIN_LE:
    case BIN_GT:
    case BIN_GE:
        if (numeric || strings) {
            result = TYPE_BOOL;
        }
        break;

    case BIN_EQ:
    case BIN_NE:
        if (numeric || left == right) {
            result = TYPE_BOOL;
        }
        break;

    case BIN_AND:
    case BIN_OR:
        if (left == TYPE_BOOL && right == TYPE_BOOL) {
            result = TYPE_BOOL;
        }
        break;
    }

    if (result == TYPE_NONE) {
        error_report(ERR_TYPE, node->line, "nekompatibilne typy operandov");
        return ERR_TYPE;
    }
    node->value_type = result;
    return ERR_OK;
}

static ErrorCode analyze_call(Context *ctx, AstNode *node) {
    const char *name = node->as.call.name;
    Symbol *func = symtable_find_function(ctx->t, name);
    if (func == NULL) {
        error_report(ERR_UNDEF, node->line, "funkcia '%s' nie je definovana", name);
        return ERR_UNDEF;
    }
    node->sym = func;

    AstNodeList *args = &node->as.call.args;
    if (args->count != func->as.func.param_count) {
        error_report(ERR_ARGS, node->line, "zly pocet argumentov funkcie '%s'", name);
        return ERR_ARGS;
    }

    for (size_t i = 0; i < args->count; i++) {
        AstNode *arg = args->items[i];
        ErrorCode err = analyze_expr(ctx, arg);
        if (err != ERR_OK) {
            return err;
        }

        AstType expected = func->as.func.param_types[i];
        bool ok = expected == TYPE_NONE || is_compatible(expected, arg->value_type);
        if (!ok) {
            error_report(ERR_ARGS, arg->line, "zly typ %zu. argumentu funkcie '%s'", i + 1, name);
            return ERR_ARGS;
        }
    }

    // navratovy typ neuvedeny v hlavicke sa odvodi analyzou volanej funkcie
    if (func->as.func.return_type == TYPE_NONE) {
        if (func->as.func.state == FUNC_IN_PROGRESS) {
            error_report(ERR_TYPE, node->line, "rekurzivna funkcia '%s' musi mat uvedeny navratovy typ",
                         name);
            return ERR_TYPE;
        }

        ErrorCode err = analyze_function(ctx->t, func);
        if (err != ERR_OK) {
            return err;
        }
    }

    node->value_type = func->as.func.return_type;
    return ERR_OK;
}

static ErrorCode analyze_expr(Context *ctx, AstNode *node) {
    switch (node->kind) {
    case NODE_INT_LITERAL:
        node->value_type = TYPE_INT;
        return ERR_OK;

    case NODE_DOUBLE_LITERAL:
        node->value_type = TYPE_DOUBLE;
        return ERR_OK;

    case NODE_STRING_LITERAL:
        node->value_type = TYPE_STRING;
        return ERR_OK;

    case NODE_BOOL_LITERAL:
        node->value_type = TYPE_BOOL;
        return ERR_OK;

    case NODE_UNIT_LITERAL:
        node->value_type = TYPE_UNIT;
        return ERR_OK;

    case NODE_IDENT:
        return analyze_ident(ctx, node);

    case NODE_UNARY_OPERATION:
        return analyze_unary(ctx, node);

    case NODE_BIN_OPERATION:
        return analyze_binary(ctx, node);

    case NODE_FUNCTION_CALL:
        return analyze_call(ctx, node);

    default:
        error_report(ERR_INTERNAL, node->line, "neocakavany uzol vo vyraze");
        return ERR_INTERNAL;
    }
}

static ErrorCode analyze_condition(Context *ctx, AstNode *condition) {
    ErrorCode err = analyze_expr(ctx, condition);
    if (err != ERR_OK) {
        return err;
    }

    if (condition->value_type != TYPE_BOOL) {
        error_report(ERR_TYPE, condition->line, "podmienka musi byt typu Boolean");
        return ERR_TYPE;
    }
    return ERR_OK;
}

static ErrorCode analyze_var_def(Context *ctx, AstNode *stmt) {
    // inicializacia sa analyzuje skor, nez je premenna viditelna
    AstNode *value = stmt->as.var_def.value;
    ErrorCode err = analyze_value(ctx, value);
    if (err != ERR_OK) {
        return err;
    }

    AstType type = stmt->as.var_def.declared_type;
    if (type == TYPE_NONE) {
        type = value->value_type;
    } else if (!is_compatible(type, value->value_type)) {
        error_report(ERR_TYPE, stmt->line, "inicializacia premennej '%s' ma nekompatibilny typ",
                     stmt->as.var_def.name);
        return ERR_TYPE;
    }

    Symbol *var;
    err = symtable_add_variable(ctx->t, stmt->as.var_def.name, stmt->line, &var);
    if (err == ERR_REDEF) {
        error_report(ERR_REDEF, stmt->line, "premenna '%s' uz je v tomto bloku definovana",
                     stmt->as.var_def.name);
        return ERR_REDEF;
    }
    if (err != ERR_OK) {
        return err;
    }

    var->as.var.type = type;
    var->as.var.is_mutable = stmt->as.var_def.is_mutable;
    stmt->sym = var;
    return ERR_OK;
}

static ErrorCode analyze_assign(Context *ctx, AstNode *stmt) {
    const char *name = stmt->as.assign.name;
    Symbol *var = symtable_find_variable(ctx->t, name);
    if (var == NULL) {
        error_report(ERR_UNDEF, stmt->line, "premenna '%s' nie je definovana", name);
        return ERR_UNDEF;
    }
    if (!var->as.var.is_mutable) {
        error_report(ERR_IMMUTABLE, stmt->line, "do '%s' nie je mozne priradit (val alebo parameter)",
                     name);
        return ERR_IMMUTABLE;
    }
    stmt->sym = var;

    AstNode *value = stmt->as.assign.value;
    ErrorCode err = analyze_value(ctx, value);
    if (err != ERR_OK) {
        return err;
    }

    if (!is_compatible(var->as.var.type, value->value_type)) {
        error_report(ERR_TYPE, stmt->line, "priradenie do '%s' ma nekompatibilny typ", name);
        return ERR_TYPE;
    }
    return ERR_OK;
}

static ErrorCode analyze_return(Context *ctx, AstNode *stmt) {
    AstType declared = ctx->func->as.func.decl->as.function.return_type;
    if (declared == TYPE_NONE) {
        error_report(ERR_TYPE, stmt->line, "funkcia s prikazom return musi mat uvedeny navratovy typ");
        return ERR_TYPE;
    }

    AstNode *value = stmt->as.return_stmt.value;
    if (value == NULL) {
        if (declared != TYPE_UNIT) {
            error_report(ERR_TYPE, stmt->line, "samostatny return je povoleny len vo funkcii typu Unit");
            return ERR_TYPE;
        }
        return ERR_OK;
    }

    ErrorCode err = analyze_expr(ctx, value);
    if (err != ERR_OK) {
        return err;
    }

    // vo funkcii typu Unit sa hodnota vyhodnoti a zahodi
    if (declared == TYPE_UNIT) {
        return ERR_OK;
    }
    if (!is_compatible(declared, value->value_type)) {
        error_report(ERR_TYPE, stmt->line, "navratova hodnota ma nekompatibilny typ");
        return ERR_TYPE;
    }
    return ERR_OK;
}

static ErrorCode analyze_statement(Context *ctx, AstNode *stmt) {
    ErrorCode err;

    switch (stmt->kind) {
    case NODE_VAR_DEF:
        return analyze_var_def(ctx, stmt);

    case NODE_ASSIGN:
        return analyze_assign(ctx, stmt);

    case NODE_RETURN:
        return analyze_return(ctx, stmt);

    case NODE_WHILE:
        err = analyze_condition(ctx, stmt->as.while_stmt.condition);
        if (err != ERR_OK) {
            return err;
        }
        return analyze_block(ctx, stmt->as.while_stmt.body);

    case NODE_IF:
        err = analyze_condition(ctx, stmt->as.if_stmt.condition);
        if (err != ERR_OK) {
            return err;
        }
        err = analyze_block(ctx, stmt->as.if_stmt.then_block);
        if (err != ERR_OK || stmt->as.if_stmt.else_block == NULL) {
            return err;
        }
        return analyze_block(ctx, stmt->as.if_stmt.else_block);

    case NODE_STANDALONE_EXPR:
        err = analyze_expr(ctx, stmt->as.standalone_expr.expr);
        stmt->value_type = stmt->as.standalone_expr.expr->value_type;
        return err;

    case NODE_BLOCK:
        return analyze_block(ctx, stmt);

    default:
        // vyraz alebo volanie priamo ako prikaz
        return analyze_expr(ctx, stmt);
    }
}

// kazdy blok je samostatny rozsah platnosti
static ErrorCode analyze_block(Context *ctx, AstNode *block) {
    ErrorCode err = symtable_scope_enter(ctx->t);
    if (err != ERR_OK) {
        return err;
    }

    AstNodeList *statements = &block->as.block.statements;
    for (size_t i = 0; i < statements->count && err == ERR_OK; i++) {
        err = analyze_statement(ctx, statements->items[i]);
    }

    symtable_scope_leave(ctx->t);
    return err;
}

// parametre su v rozsahu nad telom, telo ich teda moze prekryt
static ErrorCode analyze_params_and_body(Context *ctx) {
    ErrorCode err = symtable_scope_enter(ctx->t);
    if (err != ERR_OK) {
        return err;
    }

    AstNode *decl = ctx->func->as.func.decl;
    AstParamList *params = &decl->as.function.params;
    for (size_t i = 0; i < params->count; i++) {
        AstParam *param = &params->items[i];

        Symbol *var;
        err = symtable_add_variable(ctx->t, param->name, param->line, &var);
        if (err == ERR_REDEF) {
            error_report(ERR_REDEF, param->line, "parameter '%s' je uvedeny viackrat", param->name);
            return ERR_REDEF;
        }
        if (err != ERR_OK) {
            return err;
        }

        var->as.var.type = param->type;
        var->as.var.is_param = true;
        param->sym = var;
    }

    AstNode *body = decl->as.function.body;
    if (body->kind == NODE_BLOCK) {
        return analyze_block(ctx, body);
    }
    return analyze_expr(ctx, body);
}

// posledny prikaz zapisany priamo v bloku, NULL pre prazdny alebo chybajuci blok
// chybajuce else sa tak sprava ako vetva s ()
static AstNode *last_statement(AstNode *block) {
    if (block == NULL) {
        return NULL;
    }
    AstNodeList *statements = &block->as.block.statements;
    if (statements->count == 0) {
        return NULL;
    }
    return statements->items[statements->count - 1];
}

// vysledok posledneho prikazu bloku, ktory nie je if ani return
static AstType result_type(const AstNode *stmt) {
    if (stmt == NULL) {
        return TYPE_UNIT;
    }

    switch (stmt->kind) {
    case NODE_VAR_DEF:
    case NODE_ASSIGN:
    case NODE_WHILE:
        return TYPE_UNIT;

    default:
        return stmt->value_type;
    }
}

// vsetky vetvy koncia prikazom return, vnorene if sa overia rekurzivne
static bool all_branches_return(AstNode *if_stmt) {
    AstNode *branches[] = {last_statement(if_stmt->as.if_stmt.then_block),
                           last_statement(if_stmt->as.if_stmt.else_block)};

    for (size_t i = 0; i < 2; i++) {
        AstNode *tail = branches[i];
        if (tail == NULL) {
            return false;
        }
        if (tail->kind == NODE_IF && all_branches_return(tail)) {
            continue;
        }
        if (tail->kind != NODE_RETURN) {
            return false;
        }
    }
    return true;
}

// vysledky vsetkych vetiev su typu Unit, vnorene if sa overia rekurzivne
static bool all_branches_unit(AstNode *if_stmt) {
    AstNode *branches[] = {last_statement(if_stmt->as.if_stmt.then_block),
                           last_statement(if_stmt->as.if_stmt.else_block)};

    for (size_t i = 0; i < 2; i++) {
        AstNode *tail = branches[i];
        if (tail != NULL && tail->kind == NODE_IF) {
            if (!all_branches_unit(tail)) {
                return false;
            }
        } else if ((tail != NULL && tail->kind == NODE_RETURN) || result_type(tail) != TYPE_UNIT) {
            return false;
        }
    }
    return true;
}

// skontroluje vysledok tela voci uvedenemu navratovemu typu, alebo z neho typ odvodi
static ErrorCode check_result(Context *ctx) {
    AstNode *decl = ctx->func->as.func.decl;
    AstType declared = decl->as.function.return_type;
    const char *name = decl->as.function.name;

    // vo funkcii typu Unit sa vysledok tela zahodi
    if (declared == TYPE_UNIT) {
        return ERR_OK;
    }

    AstNode *body = decl->as.function.body;
    AstNode *tail = body->kind == NODE_BLOCK ? last_statement(body) : body;
    int line = tail != NULL ? tail->line : decl->line;

    // return sa vyskytuje len vo funkcii s uvedenym typom a hodnotu uz skontroloval
    if (tail != NULL && tail->kind == NODE_RETURN) {
        return ERR_OK;
    }

    if (tail != NULL && tail->kind == NODE_IF) {
        bool ok = declared != TYPE_NONE ? all_branches_return(tail) : all_branches_unit(tail);
        if (!ok) {
            error_report(ERR_TYPE, line, "telo funkcie '%s' nemoze koncit takymto prikazom if", name);
            return ERR_TYPE;
        }
        if (declared == TYPE_NONE) {
            ctx->func->as.func.return_type = TYPE_UNIT;
        }
        return ERR_OK;
    }

    AstType result = result_type(tail);
    if (declared == TYPE_NONE) {
        ctx->func->as.func.return_type = result;
        return ERR_OK;
    }
    if (!is_compatible(declared, result)) {
        error_report(ERR_TYPE, line, "vysledok tela funkcie '%s' ma nekompatibilny typ", name);
        return ERR_TYPE;
    }
    return ERR_OK;
}

// moze byt zavolana aj uprostred analyzy inej funkcie, preto ma vlastny ramec
static ErrorCode analyze_function(SymTable *t, Symbol *func) {
    Context ctx = {.t = t, .func = func};
    func->as.func.state = FUNC_IN_PROGRESS;

    ErrorCode err = symtable_frame_enter(t);
    if (err != ERR_OK) {
        return err;
    }
    err = analyze_params_and_body(&ctx);
    symtable_frame_leave(t);
    if (err == ERR_OK) {
        err = check_result(&ctx);
    }

    func->as.func.state = FUNC_DONE;
    return err;
}

// uz prehladane funkcie pri hladani rekurzie
typedef struct {
    Symbol **items;
    size_t count;
} Visited;

// da sa z uzla volaniami (aj neprimo) dostat do funkcie target
static bool reaches(const AstNode *node, const Symbol *target, Visited *visited) {
    if (node == NULL) {
        return false;
    }

    switch (node->kind) {
    case NODE_BLOCK:
        for (size_t i = 0; i < node->as.block.statements.count; i++) {
            if (reaches(node->as.block.statements.items[i], target, visited)) {
                return true;
            }
        }
        return false;

    case NODE_VAR_DEF:
        return reaches(node->as.var_def.value, target, visited);

    case NODE_ASSIGN:
        return reaches(node->as.assign.value, target, visited);

    case NODE_RETURN:
        return reaches(node->as.return_stmt.value, target, visited);

    case NODE_WHILE:
        return reaches(node->as.while_stmt.condition, target, visited) ||
               reaches(node->as.while_stmt.body, target, visited);

    case NODE_IF:
        return reaches(node->as.if_stmt.condition, target, visited) ||
               reaches(node->as.if_stmt.then_block, target, visited) ||
               reaches(node->as.if_stmt.else_block, target, visited);

    case NODE_STANDALONE_EXPR:
        return reaches(node->as.standalone_expr.expr, target, visited);

    case NODE_UNARY_OPERATION:
        return reaches(node->as.unary.operand, target, visited);

    case NODE_BIN_OPERATION:
        return reaches(node->as.binary.left, target, visited) ||
               reaches(node->as.binary.right, target, visited);

    case NODE_FUNCTION_CALL:
        break;

    default:
        return false;
    }

    for (size_t i = 0; i < node->as.call.args.count; i++) {
        if (reaches(node->as.call.args.items[i], target, visited)) {
            return true;
        }
    }

    Symbol *callee = node->sym;
    if (callee == target) {
        return true;
    }
    if (callee->as.func.is_builtin) {
        return false;
    }
    for (size_t i = 0; i < visited->count; i++) {
        if (visited->items[i] == callee) {
            return false;
        }
    }

    visited->items[visited->count] = callee;
    visited->count++;
    return reaches(callee->as.func.decl->as.function.body, target, visited);
}

// funkcia s priamou alebo neprimou rekurziou musi mat uvedeny navratovy typ,
// rekurziu cez funkcie s uvedenym typom analyza tiel neodhali, preto tento prechod
static ErrorCode check_recursion(AstNode *program) {
    AstNodeList *functions = &program->as.program.functions;
    Visited visited = {.items = malloc(functions->count * sizeof(Symbol *)), .count = 0};
    if (visited.items == NULL) {
        return ERR_INTERNAL;
    }

    ErrorCode err = ERR_OK;
    for (size_t i = 0; i < functions->count; i++) {
        AstNode *decl = functions->items[i];
        if (decl->as.function.return_type != TYPE_NONE) {
            continue;
        }

        visited.count = 0;
        if (reaches(decl->as.function.body, decl->sym, &visited)) {
            error_report(ERR_TYPE, decl->line, "rekurzivna funkcia '%s' musi mat uvedeny navratovy typ",
                         decl->as.function.name);
            err = ERR_TYPE;
            break;
        }
    }

    free(visited.items);
    return err;
}

ErrorCode semantic_analyze(AstNode *program, SymTable *t) {
    ErrorCode err = add_builtins(t);
    if (err != ERR_OK) {
        return err;
    }

    AstNode *main_decl;
    err = declare_functions(t, program, &main_decl);
    if (err != ERR_OK) {
        return err;
    }

    // druhy prechod: tela funkcii, niektore uz mohli byt analyzovane pri volani
    AstNodeList *functions = &program->as.program.functions;
    for (size_t i = 0; i < functions->count; i++) {
        Symbol *func = functions->items[i]->sym;
        if (func->as.func.state == FUNC_UNVISITED) {
            err = analyze_function(t, func);
            if (err != ERR_OK) {
                return err;
            }
        }
    }

    err = check_recursion(program);
    if (err != ERR_OK) {
        return err;
    }

    // uvedeny typ @main skontroloval prvy prechod, odvodeny je znamy az teraz
    if (main_decl->sym->as.func.return_type != TYPE_UNIT) {
        error_report(ERR_TYPE, main_decl->line, "funkcia @main musi mat navratovy typ Unit");
        return ERR_TYPE;
    }
    return ERR_OK;
}
