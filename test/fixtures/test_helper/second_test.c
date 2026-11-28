#include "test_helper.h"

OX_TEST(check_str_eq_fails) {
  const char *missing = nullptr;
  OX_CHECK_STR_EQ("abc", "abd");
  OX_CHECK_STR_EQ(missing, "abc");
  OX_CHECK_STR_EQ(missing, nullptr);
}

OX_TEST(passes) { OX_CHECK(true); }
