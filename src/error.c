/*
 * Autor: Oliver Horniak (xhornio00)
 */

#include "error.h"

#include <stdarg.h>
#include <stdio.h>

void error_report(ErrorCode code, int line, const char *fmt, ...) {
  va_list args;
  va_start(args, fmt);
  if (line > 0) {
    fprintf(stderr, "error %d (line %d): ", (int)code, line);
  } else {
    fprintf(stderr, "error %d: ", (int)code);
  }
  vfprintf(stderr, fmt, args);
  fputc('\n', stderr);
  va_end(args);
}
