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

// ---- Current model and USB limit --------------------------------------------------------------------

static double modelMa(const Rgb12& d, double vdd) {
  auto ch = [&](uint16_t duty, double vf, double r) {
    return vdd > vf ? LED_COUNT * (vdd - vf) / r * duty / PWM_MAX : 0.0;
  };
  return ch(d.r, LED_VF_RED_MV, LED_R_RED_OHM) + ch(d.g, LED_VF_GREEN_MV, LED_R_GREEN_OHM) +
         ch(d.b, LED_VF_BLUE_MV, LED_R_BLUE_OHM);
}

static void test_current_estimate_matches_model() {
  const Rgb12 duties[] = {{PWM_MAX, 0, 0}, {0, PWM_MAX, 0}, {0, 0, PWM_MAX}, {1234, 2345, 3456}, {0, 0, 0}};
  for (const Rgb12& d : duties) {
    for (uint16_t vdd = 3000; vdd <= 4700; vdd += 100) {
      TEST_ASSERT_DOUBLE_WITHIN(0.01, modelMa(d, vdd), estimateLedCurrentUa(d, vdd) / 1000.0);
    }
  }
}

static void test_no_limit_below_the_cap() {
  const Rgb12 dim{100, 50, 20};
  TEST_ASSERT_TRUE(estimateLedCurrentUa(dim, 4200) < USB_LED_LIMIT_MA * 1000UL);
  TEST_ASSERT_EQUAL_UINT16(SCALE_ONE, currentLimitScale(dim, 4200, USB_LED_LIMIT_MA));
}

static void test_limit_keeps_colour_ratio_and_meets_cap() {
  const Rgb12 bright{4000, 2000, 1000};
  const uint16_t vdd = 4200;
  TEST_ASSERT_TRUE(estimateLedCurrentUa(bright, vdd) > USB_LED_LIMIT_MA * 1000UL);
  const Rgb12 limited = scaleAll(bright, currentLimitScale(bright, vdd, USB_LED_LIMIT_MA));
  // Within the cap (plus rounding of the duties) ...
  TEST_ASSERT_TRUE(estimateLedCurrentUa(limited, vdd) <= USB_LED_LIMIT_MA * 1000UL + 100);
  // ... and well used (not limited far more than needed) ...
  TEST_ASSERT_TRUE(estimateLedCurrentUa(limited, vdd) >= USB_LED_LIMIT_MA * 1000UL * 97 / 100);
  // ... with the same colour: channel ratios unchanged within rounding.
  TEST_ASSERT_DOUBLE_WITHIN(0.01, 2.0, static_cast<double>(limited.r) / limited.g);
  TEST_ASSERT_DOUBLE_WITHIN(0.02, 2.0, static_cast<double>(limited.g) / limited.b);
}

static void test_usb_limiter_ramps_in_and_out() {
  const Rgb12 bright{4000, 2000, 1000};
  const uint16_t vdd = 4200;
  const uint32_t full = estimateLedCurrentUa(bright, vdd);
  const uint32_t capped = USB_LED_LIMIT_MA * 1000UL;

  UsbCurrentLimiter lim;
  lim.reset(false, 0);
  TEST_ASSERT_EQUAL_UINT32(full, estimateLedCurrentUa(lim.apply(bright, vdd, false, 10), vdd));

  // USB plugged in at t = 10: half way after half the ramp time, fully limited after it.
  const uint32_t half = estimateLedCurrentUa(lim.apply(bright, vdd, true, 10 + USB_LIMIT_RAMP_MS / 2), vdd);
  TEST_ASSERT_UINT32_WITHIN((full - capped) / 20, (full + capped) / 2, half);
  const uint32_t end = estimateLedCurrentUa(lim.apply(bright, vdd, true, 10 + USB_LIMIT_RAMP_MS), vdd);
  TEST_ASSERT_TRUE(end <= capped + 100);

  // USB removed: back to full over the same time, monotonically.
  uint32_t prev = end;
  for (uint32_t t = 11 + USB_LIMIT_RAMP_MS; t <= 10 + 2 * USB_LIMIT_RAMP_MS; ++t) {
    const uint32_t i = estimateLedCurrentUa(lim.apply(bright, vdd, false, t), vdd);
    TEST_ASSERT_TRUE(i >= prev);
    prev = i;
  }
  TEST_ASSERT_EQUAL_UINT32(full, prev);
}

static void test_usb_limiter_reset_applies_immediately() {
  // Lamp switched on with USB already present: limited in the very first frame.
  const Rgb12 bright{4000, 4000, 4000};
  UsbCurrentLimiter lim;
  lim.reset(true, 1000);
  const Rgb12 out = lim.apply(bright, 4200, true, 1000);
  TEST_ASSERT_TRUE(estimateLedCurrentUa(out, 4200) <= USB_LED_LIMIT_MA * 1000UL + 100);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_neutral_at_design_voltage);
  RUN_TEST(test_matches_formula_over_battery_range);
  RUN_TEST(test_full_battery_dims_red_less_than_green);
  RUN_TEST(test_clamped_at_extremes);
  RUN_TEST(test_monotonic_in_vdd);
  RUN_TEST(test_compensated_pipeline_never_exceeds_pwm_max);
  RUN_TEST(test_current_estimate_matches_model);
  RUN_TEST(test_no_limit_below_the_cap);
  RUN_TEST(test_limit_keeps_colour_ratio_and_meets_cap);
  RUN_TEST(test_usb_limiter_ramps_in_and_out);
  RUN_TEST(test_usb_limiter_reset_applies_immediately);
  return UNITY_END();
}
