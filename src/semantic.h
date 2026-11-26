/*
 * Autor: Ivan Smatana (xsmatai00)
 */

#ifndef IFJ26_SEMANTIC_H
#define IFJ26_SEMANTIC_H

#include "ast.h"
#include "error.h"
#include "symtable.h"

// Skontroluje program a doplni do AST value_type a sym, do tabulky vlozi
// vstavane aj pouzivatelske funkcie. Tabulka musi byt prazdna, vlastni ju
// volajuci, lebo codegen ju este potrebuje.
//
// Pre codegen: jedina implicitna konverzia je Int -> Double a semantika
// nevklada ziadne konverzne uzly. Codegen ju musi spravit sam, ked:
// - binarna operacia ma jeden operand Int a druhy Double,
// - hodnota typu Int sa priraduje do premennej, parametra alebo navratovej
//   hodnoty typu Double (porovna value_type hodnoty s typom ciela).
//
// Vrati ERR_OK alebo kod prvej najdenej chyby (3, 4, 5, 6, 7, 99).
ErrorCode semantic_analyze(AstNode *program, SymTable *t);

#endif
