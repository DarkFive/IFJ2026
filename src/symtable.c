#include "symtable.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// pociatocna velkost hasovacej tabulky, musi byt mocnina dvojky
#define TABLE_START_CAPACITY 16
// pociatocna velkost ostatnych poli, pri zaplneni sa zdvojnasobi
#define LIST_START_CAPACITY 8

// TRP s implicitnym zretazenim (otvorena adresacia, linearne skusanie),
// slot == NULL znamena prazdny, nic sa nemaze, takze netreba znacky zmazanych poloziek
typedef struct {
    Symbol **slots;
    size_t capacity;
    size_t count;
} HashTable;

struct SymTable {
    HashTable functions;

    // zasobnik rozsahov platnosti premennych, posledny je najvnutornejsi
    HashTable *scopes;
    size_t scope_count;
    size_t scope_capacity;
    int next_var_id;

    // index prveho rozsahu aktualneho ramca a zasobnik predchadzajucich
    size_t frame_base;
    size_t *frames;
    size_t frame_count;
    size_t frame_capacity;

    // vsetky vytvorene symboly, aby prezili svoj rozsah platnosti
    Symbol **symbols;
    size_t symbol_count;
    size_t symbol_capacity;
};

// djb2 od Dana Bernsteina
static size_t hash_string(const char *str) {
    uint32_t hash = 5381;
    for (const unsigned char *c = (const unsigned char *)str; *c != '\0'; c++) {
        hash = hash * 33 + *c;
    }
    return hash;
}

static ErrorCode hash_init(HashTable *table) {
    table->slots = calloc(TABLE_START_CAPACITY, sizeof(Symbol *));
    if (table->slots == NULL) {
        return ERR_INTERNAL;
    }

    table->capacity = TABLE_START_CAPACITY;
    table->count = 0;
    return ERR_OK;
}

// uvolni len pole slotov, symboly vlastni SymTable
static void hash_free(HashTable *table) {
    free(table->slots);
    table->slots = NULL;
    table->capacity = 0;
    table->count = 0;
}

// vrati slot s danym menom alebo prazdny slot, kam meno patri
static Symbol **hash_slot(const HashTable *table, const char *name) {
    size_t mask = table->capacity - 1;
    size_t i = hash_string(name) & mask;

    while (table->slots[i] != NULL && strcmp(table->slots[i]->name, name) != 0) {
        i = (i + 1) & mask;
    }
    return &table->slots[i];
}

static Symbol *hash_find(const HashTable *table, const char *name) {
    return *hash_slot(table, name);
}

// zdvojnasobi kapacitu a znovu rozhasuje vsetky symboly
static ErrorCode hash_grow(HashTable *table) {
    HashTable bigger = {
        .slots = calloc(table->capacity * 2, sizeof(Symbol *)),
        .capacity = table->capacity * 2,
        .count = table->count,
    };
    if (bigger.slots == NULL) {
        return ERR_INTERNAL;
    }

    for (size_t i = 0; i < table->capacity; i++) {
        if (table->slots[i] != NULL) {
            *hash_slot(&bigger, table->slots[i]->name) = table->slots[i];
        }
    }

    free(table->slots);
    *table = bigger;
    return ERR_OK;
}

// vlozi symbol, ktoreho meno v tabulke este nie je
static ErrorCode hash_insert(HashTable *table, Symbol *symbol) {
    // zaplnenie drzime pod 3/4, aby skusanie bolo kratke a vzdy skoncilo
    if ((table->count + 1) * 4 > table->capacity * 3) {
        ErrorCode err = hash_grow(table);
        if (err != ERR_OK) {
            return err;
        }
    }

    *hash_slot(table, symbol->name) = symbol;
    table->count++;
    return ERR_OK;
}

static void symbol_free(Symbol *symbol) {
    if (symbol->kind == SYM_FUNC) {
        free(symbol->as.func.param_types);
    }
    free(symbol->name);
    free(symbol);
}

// vytvori vynulovany symbol a zaregistruje ho v t->symbols
static Symbol *symbol_new(SymTable *t, const char *name, SymbolKind kind, int line) {
    if (t->symbol_count == t->symbol_capacity) {
        size_t new_capacity = t->symbol_capacity * 2;
        if (new_capacity == 0) {
            new_capacity = LIST_START_CAPACITY;
        }

        Symbol **new_symbols = realloc(t->symbols, new_capacity * sizeof(Symbol *));
        if (new_symbols == NULL) {
            return NULL;
        }

        t->symbols = new_symbols;
        t->symbol_capacity = new_capacity;
    }

    Symbol *symbol = calloc(1, sizeof(Symbol));
    if (symbol == NULL) {
        return NULL;
    }

    symbol->name = malloc(strlen(name) + 1);
    if (symbol->name == NULL) {
        free(symbol);
        return NULL;
    }
    strcpy(symbol->name, name);
    symbol->kind = kind;
    symbol->line = line;

    t->symbols[t->symbol_count] = symbol;
    t->symbol_count++;
    return symbol;
}

SymTable *symtable_create(void) {
    SymTable *t = calloc(1, sizeof(SymTable));
    if (t == NULL) {
        return NULL;
    }

    if (hash_init(&t->functions) != ERR_OK) {
        free(t);
        return NULL;
    }
    return t;
}

void symtable_destroy(SymTable *t) {
    if (t == NULL) {
        return;
    }

    hash_free(&t->functions);
    for (size_t i = 0; i < t->scope_count; i++) {
        hash_free(&t->scopes[i]);
    }
    free(t->scopes);
    free(t->frames);

    for (size_t i = 0; i < t->symbol_count; i++) {
        symbol_free(t->symbols[i]);
    }
    free(t->symbols);
    free(t);
}

ErrorCode symtable_add_function(SymTable *t, const char *name, int line, Symbol **out) {
    if (hash_find(&t->functions, name) != NULL) {
        return ERR_REDEF;
    }

    Symbol *symbol = symbol_new(t, name, SYM_FUNC, line);
    if (symbol == NULL) {
        return ERR_INTERNAL;
    }

    // pri chybe symbol ostane v t->symbols a uvolni ho symtable_destroy
    ErrorCode err = hash_insert(&t->functions, symbol);
    if (err != ERR_OK) {
        return err;
    }

    if (out != NULL) {
        *out = symbol;
    }
    return ERR_OK;
}

Symbol *symtable_find_function(const SymTable *t, const char *name) {
    return hash_find(&t->functions, name);
}

ErrorCode symtable_frame_enter(SymTable *t) {
    if (t->frame_count == t->frame_capacity) {
        size_t new_capacity = t->frame_capacity * 2;
        if (new_capacity == 0) {
            new_capacity = LIST_START_CAPACITY;
        }

        size_t *new_frames = realloc(t->frames, new_capacity * sizeof(size_t));
        if (new_frames == NULL) {
            return ERR_INTERNAL;
        }

        t->frames = new_frames;
        t->frame_capacity = new_capacity;
    }

    t->frames[t->frame_count] = t->frame_base;
    t->frame_count++;
    t->frame_base = t->scope_count;
    return ERR_OK;
}

void symtable_frame_leave(SymTable *t) {
    if (t->frame_count == 0) {
        return;
    }

    while (t->scope_count > t->frame_base) {
        symtable_scope_leave(t);
    }
    t->frame_count--;
    t->frame_base = t->frames[t->frame_count];
}

ErrorCode symtable_scope_enter(SymTable *t) {
    if (t->scope_count == t->scope_capacity) {
        size_t new_capacity = t->scope_capacity * 2;
        if (new_capacity == 0) {
            new_capacity = LIST_START_CAPACITY;
        }

        HashTable *new_scopes = realloc(t->scopes, new_capacity * sizeof(HashTable));
        if (new_scopes == NULL) {
            return ERR_INTERNAL;
        }

        t->scopes = new_scopes;
        t->scope_capacity = new_capacity;
    }

    ErrorCode err = hash_init(&t->scopes[t->scope_count]);
    if (err != ERR_OK) {
        return err;
    }

    t->scope_count++;
    return ERR_OK;
}

void symtable_scope_leave(SymTable *t) {
    if (t->scope_count == t->frame_base) {
        return;
    }

    t->scope_count--;
    hash_free(&t->scopes[t->scope_count]);
}

ErrorCode symtable_add_variable(SymTable *t, const char *name, int line, Symbol **out) {
    if (t->scope_count == t->frame_base) {
        return ERR_INTERNAL;
    }

    HashTable *scope = &t->scopes[t->scope_count - 1];
    if (hash_find(scope, name) != NULL) {
        return ERR_REDEF;
    }

    Symbol *symbol = symbol_new(t, name, SYM_VAR, line);
    if (symbol == NULL) {
        return ERR_INTERNAL;
    }
    symbol->as.var.unique_id = t->next_var_id;
    t->next_var_id++;

    // pri chybe symbol ostane v t->symbols a uvolni ho symtable_destroy
    ErrorCode err = hash_insert(scope, symbol);
    if (err != ERR_OK) {
        return err;
    }

    if (out != NULL) {
        *out = symbol;
    }
    return ERR_OK;
}

Symbol *symtable_find_variable(const SymTable *t, const char *name) {
    for (size_t i = t->scope_count; i > t->frame_base; i--) {
        Symbol *symbol = hash_find(&t->scopes[i - 1], name);
        if (symbol != NULL) {
            return symbol;
        }
    }
    return NULL;
}
