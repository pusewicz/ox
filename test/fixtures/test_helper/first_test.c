#include "test_helper.h"

OX_TEST(passes) {
  OX_CHECK(1 + 1 == 2);
  OX_CHECK_EQ(2 + 2, 4);
  OX_CHECK_STR_EQ("ox", "ox");
}

OX_TEST(check_fails) {
  OX_CHECK(1 == 2);
  OX_CHECK(2 == 2);
  OX_CHECK(3 == 4);
}

OX_TEST(check_eq_fails) {
  const i32 minus_one = -1;
  const u64 most = U64_MAX;
  i32 values[3] = {};
  OX_CHECK_EQ(minus_one, 1);
  OX_CHECK_EQ(I64_MIN, 0);
  OX_CHECK_EQ(most, 0U);
  OX_CHECK_EQ(1.0F / 3.0F, 0.5F);
  OX_CHECK_EQ(0.1, 0.25);
  OX_CHECK_EQ(true, false);
  OX_CHECK_EQ(ox_countof(values), 2);
  OX_CHECK_EQ(minus_one, -1);
}
