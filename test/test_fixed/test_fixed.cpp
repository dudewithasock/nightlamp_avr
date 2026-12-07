// Host tests for the Q16 helpers and the compile-time maths in fixed.h.
#include <unity.h>

#include <cmath>

#include "fixed.h"

void setUp() {}
void tearDown() {}

static void test_q16mul_identities() {
  for (uint32_t x = 0; x <= 0xFFFF; x += 7) {
    TEST_ASSERT_EQUAL_UINT16(x, q16Mul(static_cast<q16_t>(x), Q16_ONE));
    TEST_ASSERT_EQUAL_UINT16(x, q16Mul(Q16_ONE, static_cast<q16_t>(x)));
    TEST_ASSERT_EQUAL_UINT16(0, q16Mul(static_cast<q16_t>(x), 0));
  }
  TEST_ASSERT_EQUAL_UINT16(Q16_ONE, q16Mul(Q16_ONE, Q16_ONE));
}

static void test_q16mul_is_close_to_real_product() {
  for (uint32_t a = 0; a <= 0xFFFF; a += 1021) {
    for (uint32_t b = 0; b <= 0xFFFF; b += 997) {
      const double exact = (a / 65535.0) * (b / 65535.0) * 65535.0;
      TEST_ASSERT_TRUE(std::fabs(q16Mul(a, b) - exact) <= 1.0);
    }
  }
}

static void test_q16lerp_end_points() {
  TEST_ASSERT_EQUAL_UINT16(1000, q16Lerp(1000, 50000, 0));
  TEST_ASSERT_EQUAL_UINT16(50000, q16Lerp(1000, 50000, Q16_ONE));
  TEST_ASSERT_EQUAL_UINT16(50000, q16Lerp(50000, 1000, 0));
  TEST_ASSERT_EQUAL_UINT16(1000, q16Lerp(50000, 1000, Q16_ONE));
}

static void test_q16_from_ratio_clamps_and_rounds() {
  TEST_ASSERT_EQUAL_UINT16(0, q16FromRatio(-0.5));
  TEST_ASSERT_EQUAL_UINT16(Q16_ONE, q16FromRatio(1.5));
  TEST_ASSERT_EQUAL_UINT16(32768, q16FromRatio(0.5));
  TEST_ASSERT_EQUAL_UINT16(q16FromRatio(0.35), q16FromPercent(35));
}

static void test_cx_math_matches_libm() {
  const double xs[] = {1e-6, 0.001, 0.0123, 0.25, 0.5, 0.999, 1.0, 1.5, 7.0, 1234.5};
  for (double x : xs) {
    TEST_ASSERT_DOUBLE_WITHIN(1e-9 * (1 + std::fabs(std::log(x))), std::log(x), cx::ln(x));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9 * std::pow(x, 2.2), std::pow(x, 2.2), cx::pow(x, 2.2));
    TEST_ASSERT_DOUBLE_WITHIN(1e-9 * std::pow(x, 1 / 2.2), std::pow(x, 1 / 2.2), cx::pow(x, 1 / 2.2));
  }
  const double ys[] = {-20.0, -3.3, -0.1, 0.0, 0.7, 5.0};
  for (double y : ys) {
    TEST_ASSERT_DOUBLE_WITHIN(1e-9 * std::exp(y), std::exp(y), cx::exp(y));
  }
  TEST_ASSERT_EQUAL_DOUBLE(0.0, cx::pow(0.0, 2.2));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_q16mul_identities);
  RUN_TEST(test_q16mul_is_close_to_real_product);
  RUN_TEST(test_q16lerp_end_points);
  RUN_TEST(test_q16_from_ratio_clamps_and_rounds);
  RUN_TEST(test_cx_math_matches_libm);
  return UNITY_END();
}
