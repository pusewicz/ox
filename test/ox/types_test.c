#include "test_helper.h"

OX_TEST(signed_limits_have_their_values) {
  OX_CHECK_EQ(I8_MIN, -128);
  OX_CHECK_EQ(I8_MAX, 127);
  OX_CHECK_EQ(I16_MIN, -32768);
  OX_CHECK_EQ(I16_MAX, 32767);
  OX_CHECK_EQ(I32_MIN, -2147483647 - 1);
  OX_CHECK_EQ(I32_MAX, 2147483647);
  OX_CHECK_EQ(I64_MIN, -9223372036854775807 - 1);
  OX_CHECK_EQ(I64_MAX, 9223372036854775807);
}

OX_TEST(unsigned_limits_have_their_values) {
  OX_CHECK_EQ(U8_MAX, 255);
  OX_CHECK_EQ(U16_MAX, 65535);
  OX_CHECK_EQ(U32_MAX, 4294967295U);
  OX_CHECK_EQ(U64_MAX, 18446744073709551615U);
}

OX_TEST(size_limits_match_pointer_width) {
#if __SIZEOF_POINTER__ == 8
  OX_CHECK_EQ(USIZE_MAX, 18446744073709551615U);
  OX_CHECK_EQ(ISIZE_MAX, 9223372036854775807);
  OX_CHECK_EQ(ISIZE_MIN, -9223372036854775807 - 1);
#else
  OX_CHECK_EQ(USIZE_MAX, 4294967295U);
  OX_CHECK_EQ(ISIZE_MAX, 2147483647);
  OX_CHECK_EQ(ISIZE_MIN, -2147483647 - 1);
#endif
}

OX_TEST(float_limits_have_their_values) {
  OX_CHECK_EQ(F32_EPSILON, 0x1p-23F);
  OX_CHECK_EQ(F32_MAX, 0x1.fffffep127F);
  OX_CHECK_EQ(F64_EPSILON, 0x1p-52);
  OX_CHECK_EQ(F64_MAX, 0x1.fffffffffffffp1023);
}

OX_TEST(size_types_match_the_language) {
  char bytes[2] = {};
  OX_CHECK(_Generic(sizeof bytes, usize: true, default: false));
  OX_CHECK(_Generic(&bytes[1] - &bytes[0], isize: true, default: false));
}

OX_TEST(countof_counts_array_elements) {
  i32 values[3] = {};
  OX_CHECK_EQ(ox_countof(values), 3);
  OX_CHECK(_Generic(ox_countof(values), isize: true, default: false));
}

OX_TEST(sizeof_gives_isize) {
  OX_CHECK_EQ(ox_sizeof(i64), 8);
  OX_CHECK_EQ(ox_sizeof(u8[5]), 5);
  OX_CHECK(_Generic(ox_sizeof(i64), isize: true, default: false));
}
