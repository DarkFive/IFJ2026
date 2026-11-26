/*
 * Autor: Oliver Horniak (xhornio00)
 */

#include "error.h"
#include "parser.h"
int main(void) {
  ErrorCode result = parser_run();
  return (int)result;
}
