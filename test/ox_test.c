#include "check.h"
#include "ox.h"

#include <stdio.h>
#include <string.h>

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

int main(void) {
  test_version_string_matches_project_version();
  test_version_parts_match_version_string();
  test_runtime_version_matches_header();
  return check_failures() == 0 ? 0 : 1;
}
