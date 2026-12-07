// Host tests for the LED electrical model: VDD compensation (led_model.h).
#include <unity.h>

#include <cmath>

#include "config.h"
#include "led_model.h"

void setUp() {}
void tearDown() {}

static uint16_t idealQ12(double vdd, double vf) {
  double s = (V_DESIGN_MV - vf) / (vdd - vf);
  if (s < VDD_COMP_MIN_Q12 / 4096.0) s = VDD_COMP_MIN_Q12 / 4096.0;
  if (s > VDD_COMP_MAX_Q12 / 4096.0) s = VDD_COMP_MAX_Q12 / 4096.0;
  return static_cast<uint16_t>(std::lround(s * 4096));
}

static void test_neutral_at_design_voltage() {
  const ChannelScale s = vddCompensation(V_DESIGN_MV);
  TEST_ASSERT_EQUAL_UINT16(SCALE_ONE, s.r);
  TEST_ASSERT_EQUAL_UINT16(SCALE_ONE, s.g);
  TEST_ASSERT_EQUAL_UINT16(SCALE_ONE, s.b);
}

static void test_matches_formula_over_battery_range() {
  for (uint16_t vdd = 3000; vdd <= 4700; vdd += 10) {
    TEST_ASSERT_UINT16_WITHIN(1, idealQ12(vdd, LED_VF_RED_MV), vddCompensationScale(vdd, LED_VF_RED_MV));
    TEST_ASSERT_UINT16_WITHIN(1, idealQ12(vdd, LED_VF_GREEN_MV), vddCompensationScale(vdd, LED_VF_GREEN_MV));
  }
}

static void test_full_battery_dims_red_less_than_green() {
  // At 4.2 V red (low Vf) needs less correction than green/blue (Vf close to V_DESIGN).
  const ChannelScale s = vddCompensation(4200);
  TEST_ASSERT_TRUE(s.r < SCALE_ONE && s.g < SCALE_ONE);
  TEST_ASSERT_TRUE(s.r > s.g);
}

static void test_clamped_at_extremes() {
  TEST_ASSERT_EQUAL_UINT16(VDD_COMP_MAX_Q12, vddCompensationScale(2900, 3000));  // VDD below Vf
  TEST_ASSERT_EQUAL_UINT16(VDD_COMP_MAX_Q12, vddCompensationScale(3000, 3000));  // VDD == Vf
  TEST_ASSERT_EQUAL_UINT16(VDD_COMP_MIN_Q12, vddCompensationScale(9000, 3000));
}

static void test_monotonic_in_vdd() {
  uint16_t prev = 0xFFFF;
  for (uint16_t vdd = 2500; vdd <= 6000; vdd += 5) {
    const uint16_t s = vddCompensationScale(vdd, LED_VF_GREEN_MV);
    TEST_ASSERT_TRUE(s <= prev);
    prev = s;
  }
}

static void test_compensated_pipeline_never_exceeds_pwm_max() {
  const ChannelScale low = vddCompensation(3000);  // maximum boost
  for (uint32_t h = 0; h <= 0xFFFF; h += 997) {
    const Rgb12 c = computeChannels(static_cast<uint16_t>(h), Q16_ONE, low);
    TEST_ASSERT_TRUE(c.r <= PWM_MAX && c.g <= PWM_MAX && c.b <= PWM_MAX);
  }
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_neutral_at_design_voltage);
  RUN_TEST(test_matches_formula_over_battery_range);
  RUN_TEST(test_full_battery_dims_red_less_than_green);
  RUN_TEST(test_clamped_at_extremes);
  RUN_TEST(test_monotonic_in_vdd);
  RUN_TEST(test_compensated_pipeline_never_exceeds_pwm_max);
  return UNITY_END();
}
