// Host test: config.h must stay free of Arduino/AVR headers and its values must be sane.
#include <unity.h>

#include "config.h"

void setUp() {}
void tearDown() {}

static void test_led_model_values_are_plausible() {
  TEST_ASSERT_TRUE(LED_COUNT > 0);
  TEST_ASSERT_TRUE(LED_R_RED_OHM > 0 && LED_R_GREEN_OHM > 0 && LED_R_BLUE_OHM > 0);
  // Vf must be clearly below the lowest battery voltage the lamp is lit at (~3.3 V), otherwise a
  // channel would hardly conduct and the VDD compensation maths would explode.
  TEST_ASSERT_TRUE(LED_VF_RED_MV < 3300);
  TEST_ASSERT_TRUE(LED_VF_GREEN_MV < 3300);
  TEST_ASSERT_TRUE(LED_VF_BLUE_MV < 3300);
}

static void test_sunset_durations_increase_with_the_dip_code() {
  for (int i = 1; i < 4; ++i) TEST_ASSERT_TRUE(SUNSET_DURATION_MS[i] > SUNSET_DURATION_MS[i - 1]);
}

static void test_white_balance_factors_are_fractions() {
  // The pipeline can only dim a channel, never boost it beyond full duty.
  TEST_ASSERT_TRUE(WB_RED_LINEAR > 0.0 && WB_RED_LINEAR <= 1.0);
  TEST_ASSERT_TRUE(WB_GREEN_LINEAR > 0.0 && WB_GREEN_LINEAR <= 1.0);
  TEST_ASSERT_TRUE(WB_BLUE_LINEAR > 0.0 && WB_BLUE_LINEAR <= 1.0);
  // At least one channel keeps its full range, otherwise the lamp wastes brightness.
  TEST_ASSERT_TRUE(WB_RED_LINEAR == 1.0 || WB_GREEN_LINEAR == 1.0 || WB_BLUE_LINEAR == 1.0);
}

static void test_warm_white_is_a_colour() {
  TEST_ASSERT_TRUE(WARM_WHITE_R > 0 || WARM_WHITE_G > 0 || WARM_WHITE_B > 0);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_led_model_values_are_plausible);
  RUN_TEST(test_sunset_durations_increase_with_the_dip_code);
  RUN_TEST(test_white_balance_factors_are_fractions);
  RUN_TEST(test_warm_white_is_a_colour);
  return UNITY_END();
}
