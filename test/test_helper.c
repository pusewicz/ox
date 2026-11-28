#include "test_helper.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static OxTestCase *ox_test_first = nullptr;
static isize ox_test_failed_checks = 0;

static isize ox_test_length(const char *text) { return (isize)strlen(text); }

static i32 ox_test_compare_text(const char *a, isize a_length, const char *b, isize b_length) {
  const isize shorter = a_length < b_length ? a_length : b_length;
  const i32 order = memcmp(a, b, (usize)shorter);
  if (order != 0)
    return order;
  return (a_length > b_length) - (a_length < b_length);
}

static void ox_test_find_suite(OxTestCase *test) {
  const char *start = test->file;
  for (const char *c = test->file; *c != '\0'; c++)
    if (*c == '/' || *c == '\\')
      start = c + 1;
  const char *dot = strrchr(start, '.');
  isize length = dot == nullptr ? ox_test_length(start) : dot - start;
  const char suffix[] = "_test";
  const isize suffix_length = ox_countof(suffix) - 1;
  if (length > suffix_length &&
      memcmp(start + length - suffix_length, suffix, (usize)suffix_length) == 0)
    length -= suffix_length;
  test->suite = start;
  test->suite_length = length;
}

static i32 ox_test_compare(const OxTestCase *a, const OxTestCase *b) {
  i32 order = ox_test_compare_text(a->suite, a->suite_length, b->suite, b->suite_length);
  if (order == 0)
    order = strcmp(a->name, b->name);
  if (order == 0)
    order = strcmp(a->file, b->file);
  if (order == 0)
    order = (a->line > b->line) - (a->line < b->line);
  return order;
}

void ox_test_register(OxTestCase *test) {
  ox_test_find_suite(test);
  OxTestCase **link = &ox_test_first;
  while (*link != nullptr && ox_test_compare(*link, test) < 0)
    link = &(*link)->next;
  test->next = *link;
  *link = test;
}

static void ox_test_print_name(FILE *stream, const OxTestCase *test) {
  fprintf(stream, "%.*s.%s", (i32)test->suite_length, test->suite, test->name);
}

static void ox_test_fail(const char *expression, const char *file, i32 line) {
  ox_test_failed_checks++;
  printf("%s:%" PRId32 ": check failed: %s", file, line, expression);
}

static void ox_test_end_failure(void) {
  printf("\n");
  fflush(stdout);
}

void ox_test_check(bool passed, const char *expression, const char *file, i32 line) {
  if (passed)
    return;
  ox_test_fail(expression, file, line);
  ox_test_end_failure();
}

static void ox_test_print_value(OxTestValue value) {
  switch (value.kind) {
  case OX_TEST_VALUE_SIGNED:
    if (value.bits <= (u64)I64_MAX)
      printf("%" PRId64, (i64)value.bits);
    else
      printf("%" PRId64, -(i64)~value.bits - 1);
    return;
  case OX_TEST_VALUE_UNSIGNED:
    printf("%" PRIu64, value.bits);
    return;
  case OX_TEST_VALUE_F32:
    printf("%.9g", value.number);
    return;
  case OX_TEST_VALUE_F64:
    printf("%.17g", value.number);
    return;
  }
}

void ox_test_check_eq(bool passed, OxTestValue left, OxTestValue right, const char *expression,
                      const char *file, i32 line) {
  if (passed)
    return;
  ox_test_fail(expression, file, line);
  printf(": ");
  ox_test_print_value(left);
  printf(" != ");
  ox_test_print_value(right);
  ox_test_end_failure();
}

static void ox_test_print_string(const char *text) {
  if (text == nullptr)
    printf("nullptr");
  else
    printf("\"%s\"", text);
}

void ox_test_check_str_eq(const char *left, const char *right, const char *expression,
                          const char *file, i32 line) {
  if (left == right || (left != nullptr && right != nullptr && strcmp(left, right) == 0))
    return;
  ox_test_fail(expression, file, line);
  printf(": ");
  ox_test_print_string(left);
  printf(" != ");
  ox_test_print_string(right);
  ox_test_end_failure();
}

static bool ox_test_in_suite(const OxTestCase *test, const char *suite, isize suite_length) {
  return ox_test_compare_text(test->suite, test->suite_length, suite, suite_length) == 0;
}

static bool ox_test_names_are_unique(void) {
  bool unique = true;
  for (const OxTestCase *test = ox_test_first; test != nullptr; test = test->next) {
    const OxTestCase *next = test->next;
    if (next == nullptr || !ox_test_in_suite(next, test->suite, test->suite_length) ||
        strcmp(test->name, next->name) != 0)
      continue;
    fprintf(stderr, "%s:%" PRId32 ": duplicate test name: ", next->file, next->line);
    ox_test_print_name(stderr, next);
    fprintf(stderr, "\n%s:%" PRId32 ": note: first test with this name\n", test->file, test->line);
    unique = false;
  }
  return unique;
}

static bool ox_test_matches(const OxTestCase *test, const char *selector) {
  if (selector == nullptr)
    return true;
  const char *dot = strchr(selector, '.');
  if (dot == nullptr)
    return ox_test_in_suite(test, selector, ox_test_length(selector));
  if (!ox_test_in_suite(test, selector, dot - selector))
    return false;
  return strcmp(test->name, dot + 1) == 0;
}

static bool ox_test_selects_any(const char *selector) {
  for (const OxTestCase *test = ox_test_first; test != nullptr; test = test->next)
    if (ox_test_matches(test, selector))
      return true;
  return false;
}

typedef struct OxTestTally {
  isize total;
  isize failed;
} OxTestTally;

static void ox_test_run(const OxTestCase *test, OxTestTally *tally) {
  ox_test_failed_checks = 0;
  test->run();
  const bool passed = ox_test_failed_checks == 0;
  printf("%s ", passed ? "ok  " : "FAIL");
  ox_test_print_name(stdout, test);
  printf("\n");
  fflush(stdout);
  tally->total++;
  if (!passed)
    tally->failed++;
}

static void ox_test_run_selected(const char *selector, OxTestTally *tally) {
  for (const OxTestCase *test = ox_test_first; test != nullptr; test = test->next)
    if (ox_test_matches(test, selector))
      ox_test_run(test, tally);
}

int main(int argc, char *argv[]) {
  if (ox_test_first == nullptr) {
    fprintf(stderr, "no tests registered\n");
    return 1;
  }
  if (!ox_test_names_are_unique())
    return 1;

  if (argc == 2 && strcmp(argv[1], "--list") == 0) {
    for (const OxTestCase *test = ox_test_first; test != nullptr; test = test->next) {
      ox_test_print_name(stdout, test);
      printf("\n");
    }
    return 0;
  }

  for (i32 i = 1; i < argc; i++) {
    if (argv[i][0] == '-') {
      fprintf(stderr, "unknown option: %s\n", argv[i]);
      fprintf(stderr,
              "arguments: --list, or the suites and tests to run, as suite or suite.test\n");
      return 1;
    }
    if (!ox_test_selects_any(argv[i])) {
      fprintf(stderr, "unknown test: %s\n", argv[i]);
      return 1;
    }
  }

  OxTestTally tally = {};
  if (argc == 1)
    ox_test_run_selected(nullptr, &tally);
  for (i32 i = 1; i < argc; i++)
    ox_test_run_selected(argv[i], &tally);
  printf("%td passed, %td failed\n", tally.total - tally.failed, tally.failed);
  return tally.failed == 0 ? 0 : 1;
}
