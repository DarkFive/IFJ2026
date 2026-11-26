/*
 * Autor: Ivan Smatana (xsmatai00)
 */

#ifndef IFJ26_SYMTABLE_H
#define IFJ26_SYMTABLE_H

#include <stdbool.h>
#include <stddef.h>

#include "ast.h"
#include "error.h"

// ADT tabulka symbolov, vnutorna reprezentacia (TRP-izp) je skryta v symtable.c
typedef struct SymTable SymTable;

typedef enum { SYM_VAR, SYM_FUNC } SymbolKind;

// pouziva sa pri odvodeni navratoveho typu funkcii bez uvedeneho typu
typedef enum { FUNC_UNVISITED, FUNC_IN_PROGRESS, FUNC_DONE } FuncState;

typedef struct Symbol {
  char *name; // vlastna kopia, uvolni ju tabulka
  SymbolKind kind;
  int line;

  union {
    struct {
      AstType type;
      bool is_mutable; // var = true, val a parameter = false
      bool is_param;
      int unique_id; // unikatne v celom programe, pre codegen
    } var;

    struct {
      AstType *param_types; // alokuje pouzivatel cez malloc, uvolni tabulka
      size_t param_count;
      AstType return_type; // TYPE_NONE ak este nie je znamy
      bool is_builtin;
      FuncState state;
      AstNode *decl; // NULL pri vstavanych funkciach
    } func;
  } as;
} Symbol;

// vytvori prazdnu tabulku, pri nedostatku pamate vrati NULL
SymTable *symtable_create(void);

// uvolni tabulku so vsetkymi symbolmi, ktore do nej boli pridane, NULL je
// povolene
void symtable_destroy(SymTable *t);

// prida vynulovany symbol funkcie, ak uz existuje vrati ERR_REDEF
ErrorCode symtable_add_function(SymTable *t, const char *name, int line,
                                Symbol **out);

// ak funkcia neexistuje vrati NULL
Symbol *symtable_find_function(const SymTable *t, const char *name);

// otvori novy ramec funkcie, premenne z predchadzajucich ramcov nie su vidiet,
// pouziva sa pri analyze funkcie uprostred inej funkcie
ErrorCode symtable_frame_enter(SymTable *t);

// zatvori aktualny ramec aj so vsetkymi jeho rozsahmi
void symtable_frame_leave(SymTable *t);

// otvori novy najvnutornejsi rozsah platnosti pre premenne
ErrorCode symtable_scope_enter(SymTable *t);

// zatvori najvnutornejsi rozsah, jeho symboly ostanu platne az do
// symtable_destroy
void symtable_scope_leave(SymTable *t);

// prida vynulovany symbol premennej s novym unique_id do najvnutornejsieho
// rozsahu, ak uz v tom rozsahu existuje vrati ERR_REDEF
ErrorCode symtable_add_variable(SymTable *t, const char *name, int line,
                                Symbol **out);

// hlada v rozsahoch aktualneho ramca od najvnutornejsieho, ak nenajde vrati
// NULL
Symbol *symtable_find_variable(const SymTable *t, const char *name);

#endif
