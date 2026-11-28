#include "internal.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>

[[gnu::format(printf, 2, 0)]] static void write_line(const char *prefix, const char *format,
                                                     va_list args) {
  fputs(prefix, stderr);
  vfprintf(stderr, format, args);
  fputc('\n', stderr);
  fflush(stderr);
}

void ox_report(const char *format, ...) {
  va_list args;
  va_start(args, format);
  write_line("ox: ", format, args);
  va_end(args);
}

void ox_fatal(const char *format, ...) {
  va_list args;
  va_start(args, format);
  write_line("ox: fatal: ", format, args);
  va_end(args);
  abort();
}
