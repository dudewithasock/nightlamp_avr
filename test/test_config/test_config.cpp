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

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_led_model_values_are_plausible);
  return UNITY_END();
}
