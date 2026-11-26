/*
 * Autor: Oliver Horniak (xhornio00)
 */

#ifndef IFJ26_ERROR_H
#define IFJ26_ERROR_H

typedef enum {
  ERR_OK = 0,         /*< preklad bez chyby */
  ERR_LEX = 1,        /*< lexikalni chyba (lexem, komentar, odsazeni) */
  ERR_SYNTAX = 2,     /*< syntakticka chyba, chybejici prolog, bloky */
  ERR_UNDEF = 3,      /*< nedefinovana funkce/promenna/typ, chybi @main */
  ERR_REDEF = 4,      /*< redefinice funkce/promenne/typu */
  ERR_ARGS = 5,       /*< spatny pocet/typ argumentu, parametry @main */
  ERR_TYPE = 6,       /*< typova kompatibilita nebo odvozeni typu */
  ERR_IMMUTABLE = 7,  /*< zapis do val nebo parametru */
  ERR_SEM_OTHER = 10, /*< ostatni semanticke chyby */
  ERR_RUNTIME = 40,   /*< behova chyba (generovana do ciloveho kodu) */
  ERR_INTERNAL = 99   /*< interni chyba prekladace (napr. malloc) */
} ErrorCode;

/**
 * Vypise chybove hlaseni na stderr (format jako printf).
 * @param code kod chyby
 * @param line cislo radku ve zdrojaku (0 = neznamy)
 * @param fmt  formatovaci retezec
 */
void error_report(ErrorCode code, int line, const char *fmt, ...);

#endif
