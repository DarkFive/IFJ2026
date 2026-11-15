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

ErrorCode semantic_analyze(AstNode *program, SymTable *t) {
    ErrorCode err = add_builtins(t);
    if (err != ERR_OK) {
        return err;
    }

    AstNode *main_decl;
    return declare_functions(t, program, &main_decl);
}
