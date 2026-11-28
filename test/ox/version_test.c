#include "ox.h"
#include "test_helper.h"

#include <stdio.h>

OX_TEST(string_matches_project_version) {
  OX_CHECK_STR_EQ(OX_VERSION_STRING, OX_TEST_PROJECT_VERSION);
}

OX_TEST(parts_match_version_string) {
  char text[32] = {};
  snprintf(text, sizeof text, "%d.%d.%d", OX_VERSION_MAJOR, OX_VERSION_MINOR, OX_VERSION_PATCH);
  OX_CHECK_STR_EQ(text, OX_VERSION_STRING);
}

OX_TEST(runtime_matches_header) {
  OxVersion version = ox_version();
  OX_CHECK_EQ(version.major, OX_VERSION_MAJOR);
  OX_CHECK_EQ(version.minor, OX_VERSION_MINOR);
  OX_CHECK_EQ(version.patch, OX_VERSION_PATCH);
}
