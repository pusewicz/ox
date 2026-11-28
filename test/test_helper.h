#ifndef OX_TEST_HELPER_H
#define OX_TEST_HELPER_H

#include "ox/types.h"

typedef struct OxTestCase OxTestCase;

struct OxTestCase {
  const char *name;
  const char *file;
  i32 line;
  void (*run)(void);
  const char *suite;
  isize suite_length;
  OxTestCase *next;
};

typedef enum OxTestValueKind {
  OX_TEST_VALUE_SIGNED,
  OX_TEST_VALUE_UNSIGNED,
  OX_TEST_VALUE_F32,
  OX_TEST_VALUE_F64,
} OxTestValueKind;

typedef struct OxTestValue {
  OxTestValueKind kind;
  u64 bits;
  f64 number;
} OxTestValue;

void ox_test_register(OxTestCase *test);
void ox_test_check(bool passed, const char *expression, const char *file, i32 line);
void ox_test_check_eq(bool passed, OxTestValue left, OxTestValue right, const char *expression,
                      const char *file, i32 line);
void ox_test_check_str_eq(const char *left, const char *right, const char *expression,
                          const char *file, i32 line);

#define OX_TEST(test_name)                                                                         \
  static void ox_test_run_##test_name(void);                                                       \
  static OxTestCase ox_test_case_##test_name = {                                                   \
      .name = #test_name,                                                                          \
      .file = __FILE__,                                                                            \
      .line = __LINE__,                                                                            \
      .run = ox_test_run_##test_name,                                                              \
  };                                                                                               \
  [[gnu::constructor]] static void ox_test_register_##test_name(void) {                            \
    ox_test_register(&ox_test_case_##test_name);                                                   \
  }                                                                                                \
  static void ox_test_run_##test_name(void)

#define OX_TEST_VALUE(x)                                                                           \
  _Generic((x),                                                                                    \
      f32: (OxTestValue){.kind = OX_TEST_VALUE_F32, .number = (f64)(x)},                           \
      f64: (OxTestValue){.kind = OX_TEST_VALUE_F64, .number = (f64)(x)},                           \
      default: (OxTestValue){.kind = (typeof(x))-1 < (typeof(x))0 ? OX_TEST_VALUE_SIGNED           \
                                                                  : OX_TEST_VALUE_UNSIGNED,        \
                             .bits = (u64)(x)})

#define OX_CHECK(expression) ox_test_check((expression), #expression, __FILE__, __LINE__)

#define OX_CHECK_EQ(left, right)                                                                   \
  do {                                                                                             \
    typeof(left) ox_test_left = (left);                                                            \
    typeof(right) ox_test_right = (right);                                                         \
    ox_test_check_eq(ox_test_left == ox_test_right, OX_TEST_VALUE(ox_test_left),                   \
                     OX_TEST_VALUE(ox_test_right), #left " == " #right, __FILE__, __LINE__);       \
  } while (false)

#define OX_CHECK_STR_EQ(left, right)                                                               \
  ox_test_check_str_eq((left), (right), #left " == " #right, __FILE__, __LINE__)

#endif
