#include "check.h"

#include <stdio.h>

static int failures = 0;

void check(bool condition, const char *expression, const char *file, int line) {
  if (condition)
    return;
  fprintf(stderr, "%s:%d: check failed: %s\n", file, line, expression);
  failures++;
}

int check_failures(void) { return failures; }
