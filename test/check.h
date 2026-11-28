#ifndef OX_TEST_CHECK_H
#define OX_TEST_CHECK_H

#include "ox/types.h"

#include <inttypes.h>
#include <stdio.h>

static isize failures = 0;

static void check(bool condition, const char *expression, const char *file, i32 line) {
  if (condition)
    return;
  fprintf(stderr, "%s:%" PRId32 ": check failed: %s\n", file, line, expression);
  failures++;
}

#define CHECK(expression) check((expression), #expression, __FILE__, __LINE__)

#endif
