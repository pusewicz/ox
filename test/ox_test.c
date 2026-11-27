#include "ox.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static isize failures = 0;

static void check(bool condition, const char *expression, const char *file, i32 line) {
  if (condition)
    return;
  fprintf(stderr, "%s:%" PRId32 ": check failed: %s\n", file, line, expression);
  failures++;
}

#define CHECK(expression) check((expression), #expression, __FILE__, __LINE__)

static void test_version_string_matches_project_version(void) {
  CHECK(strcmp(OX_VERSION_STRING, OX_TEST_PROJECT_VERSION) == 0);
}

static void test_version_parts_match_version_string(void) {
  char text[32] = {};
  snprintf(text, sizeof text, "%d.%d.%d", OX_VERSION_MAJOR, OX_VERSION_MINOR, OX_VERSION_PATCH);
  CHECK(strcmp(text, OX_VERSION_STRING) == 0);
}

static void test_runtime_version_matches_header(void) {
  OxVersion version = ox_version();
  CHECK(version.major == OX_VERSION_MAJOR);
  CHECK(version.minor == OX_VERSION_MINOR);
  CHECK(version.patch == OX_VERSION_PATCH);
}

static void test_signed_limits_have_their_values(void) {
  CHECK(I8_MIN == -128);
  CHECK(I8_MAX == 127);
  CHECK(I16_MIN == -32768);
  CHECK(I16_MAX == 32767);
  CHECK(I32_MIN == -2147483647 - 1);
  CHECK(I32_MAX == 2147483647);
  CHECK(I64_MIN == -9223372036854775807 - 1);
  CHECK(I64_MAX == 9223372036854775807);
}

static void test_unsigned_limits_have_their_values(void) {
  CHECK(U8_MAX == 255);
  CHECK(U16_MAX == 65535);
  CHECK(U32_MAX == 4294967295U);
  CHECK(U64_MAX == 18446744073709551615U);
}

static void test_size_limits_match_pointer_width(void) {
#if __SIZEOF_POINTER__ == 8
  CHECK(USIZE_MAX == 18446744073709551615U);
  CHECK(ISIZE_MAX == 9223372036854775807);
  CHECK(ISIZE_MIN == -9223372036854775807 - 1);
#else
  CHECK(USIZE_MAX == 4294967295U);
  CHECK(ISIZE_MAX == 2147483647);
  CHECK(ISIZE_MIN == -2147483647 - 1);
#endif
}

static void test_float_limits_have_their_values(void) {
  CHECK(F32_EPSILON == 0x1p-23F);
  CHECK(F32_MAX == 0x1.fffffep127F);
  CHECK(F64_EPSILON == 0x1p-52);
  CHECK(F64_MAX == 0x1.fffffffffffffp1023);
}

static void test_size_types_match_the_language(void) {
  char bytes[2] = {};
  CHECK(_Generic(sizeof bytes, usize: true, default: false));
  CHECK(_Generic(&bytes[1] - &bytes[0], isize: true, default: false));
}

static void test_countof_counts_array_elements(void) {
  i32 values[3] = {};
  CHECK(ox_countof(values) == 3);
  CHECK(_Generic(ox_countof(values), isize: true, default: false));
}

static void test_sizeof_gives_isize(void) {
  CHECK(ox_sizeof(i64) == 8);
  CHECK(ox_sizeof(u8[5]) == 5);
  CHECK(_Generic(ox_sizeof(i64), isize: true, default: false));
}

int main(void) {
  test_version_string_matches_project_version();
  test_version_parts_match_version_string();
  test_runtime_version_matches_header();
  test_signed_limits_have_their_values();
  test_unsigned_limits_have_their_values();
  test_size_limits_match_pointer_width();
  test_float_limits_have_their_values();
  test_size_types_match_the_language();
  test_countof_counts_array_elements();
  test_sizeof_gives_isize();
  return failures == 0 ? 0 : 1;
}
