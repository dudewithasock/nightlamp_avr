// Host tests for the colour pipeline (color.h).
#include <unity.h>

#include <cmath>
#include <cstdlib>

#include "color.h"
#include "config.h"

void setUp() {}
void tearDown() {}

static constexpr uint16_t HUE_RED = 0;
static constexpr uint16_t HUE_GREEN = 21845;  // 65536 / 3
static constexpr uint16_t HUE_BLUE = 43690;   // 2 * 65536 / 3

static void test_hue_primaries() {
  const Rgb16 r = hueToRgb(HUE_RED);
  TEST_ASSERT_EQUAL_UINT16(0xFFFF, r.r);
  TEST_ASSERT_EQUAL_UINT16(0, r.g);
  TEST_ASSERT_EQUAL_UINT16(0, r.b);

  // 65536/3 is not an integer, so the neighbouring component is a few LSB above 0.
  const Rgb16 g = hueToRgb(HUE_GREEN);
  TEST_ASSERT_EQUAL_UINT16(0xFFFF, g.g);
  TEST_ASSERT_TRUE(g.r <= 6);
  TEST_ASSERT_EQUAL_UINT16(0, g.b);

  const Rgb16 b = hueToRgb(HUE_BLUE);
  TEST_ASSERT_EQUAL_UINT16(0xFFFF, b.b);
  TEST_ASSERT_TRUE(b.g <= 6);
  TEST_ASSERT_EQUAL_UINT16(0, b.r);
}

static void test_hue_is_continuous_and_wraps() {
  Rgb16 prev = hueToRgb(0xFFFF);  // compare 65535 -> 0 as well
  for (uint32_t h = 0; h <= 0xFFFF; ++h) {
    const Rgb16 c = hueToRgb(static_cast<uint16_t>(h));
    TEST_ASSERT_TRUE(std::abs(c.r - prev.r) <= 6);
    TEST_ASSERT_TRUE(std::abs(c.g - prev.g) <= 6);
    TEST_ASSERT_TRUE(std::abs(c.b - prev.b) <= 6);
    // Full saturation: one component is always at full scale.
    TEST_ASSERT_TRUE(c.r == 0xFFFF || c.g == 0xFFFF || c.b == 0xFFFF);
    prev = c;
  }
}

static void test_pipeline_primaries_hit_channel_maxima() {
  // At full level each primary reaches its white-balance limit (linear light factor x PWM_MAX).
  const Rgb12 r = computeChannels(HUE_RED, Q16_ONE);
  TEST_ASSERT_INT_WITHIN(2, std::lround(WB_RED_LINEAR * PWM_MAX), r.r);
  TEST_ASSERT_EQUAL_UINT16(0, r.g);
  TEST_ASSERT_EQUAL_UINT16(0, r.b);

  const Rgb12 g = computeChannels(HUE_GREEN, Q16_ONE);
  TEST_ASSERT_INT_WITHIN(2, std::lround(WB_GREEN_LINEAR * PWM_MAX), g.g);
  TEST_ASSERT_EQUAL_UINT16(0, g.b);

  const Rgb12 b = computeChannels(HUE_BLUE, Q16_ONE);
  TEST_ASSERT_INT_WITHIN(2, std::lround(WB_BLUE_LINEAR * PWM_MAX), b.b);
  TEST_ASSERT_EQUAL_UINT16(0, b.r);
}

static void test_level_zero_is_off() {
  for (uint32_t h = 0; h <= 0xFFFF; h += 257) {
    const Rgb12 c = computeChannels(static_cast<uint16_t>(h), 0);
    TEST_ASSERT_EQUAL_UINT16(0, c.r);
    TEST_ASSERT_EQUAL_UINT16(0, c.g);
    TEST_ASSERT_EQUAL_UINT16(0, c.b);
  }
}

static void test_output_is_monotonic_in_level() {
  const uint16_t hues[] = {HUE_RED, 5461, HUE_GREEN, 32768, HUE_BLUE, 54613};
  for (uint16_t hue : hues) {
    Rgb12 prev = computeChannels(hue, 0);
    for (uint32_t level = 1; level <= 0xFFFF; ++level) {
      const Rgb12 c = computeChannels(hue, static_cast<q16_t>(level));
      TEST_ASSERT_TRUE(c.r >= prev.r && c.g >= prev.g && c.b >= prev.b);
      prev = c;
    }
  }
}

static void test_gamma_curve() {
  TEST_ASSERT_EQUAL_UINT16(0, gammaToPwm(0));
  TEST_ASSERT_EQUAL_UINT16(PWM_MAX, gammaToPwm(Q16_ONE));
  uint16_t prev = 0;
  for (uint32_t level = 0; level <= 0xFFFF; ++level) {
    const uint16_t d = gammaToPwm(static_cast<q16_t>(level));
    TEST_ASSERT_TRUE(d >= prev);
    TEST_ASSERT_TRUE(d <= PWM_MAX);
    // Within 1.5 counts of the ideal curve (interpolation error is largest at the top).
    const double ideal = std::pow(level / 65536.0, GAMMA) * PWM_MAX;
    TEST_ASSERT_TRUE(std::fabs(d - ideal) <= 1.5);
    prev = d;
  }
}

static void test_gamma_reaches_every_dim_pwm_code() {
  // The dim end matters most for a night lamp: no PWM count may be skipped there.
  bool seen[65] = {};
  for (uint32_t level = 0; level <= 0xFFFF; ++level) {
    const uint16_t d = gammaToPwm(static_cast<q16_t>(level));
    if (d <= 64) seen[d] = true;
  }
  for (int i = 0; i <= 64; ++i) TEST_ASSERT_TRUE_MESSAGE(seen[i], "skipped PWM code");
}

static void test_channel_scale_clamps_and_keeps_lit_channels_lit() {
  TEST_ASSERT_EQUAL_UINT16(PWM_MAX, scaleDuty(PWM_MAX, 0xFFFF));
  TEST_ASSERT_EQUAL_UINT16(PWM_MAX, scaleDuty(3000, 2 * SCALE_ONE));
  TEST_ASSERT_EQUAL_UINT16(1500, scaleDuty(3000, SCALE_ONE / 2));
  TEST_ASSERT_EQUAL_UINT16(1, scaleDuty(1, 1));  // dimmed, but not switched off
  TEST_ASSERT_EQUAL_UINT16(0, scaleDuty(1000, 0));
  TEST_ASSERT_EQUAL_UINT16(0, scaleDuty(0, SCALE_ONE));

  const ChannelScale huge{0xFFFF, 0xFFFF, 0xFFFF};
  for (uint32_t h = 0; h <= 0xFFFF; h += 1111) {
    const Rgb12 c = computeChannels(static_cast<uint16_t>(h), Q16_ONE, huge);
    TEST_ASSERT_TRUE(c.r <= PWM_MAX && c.g <= PWM_MAX && c.b <= PWM_MAX);
  }
}

static void test_scale_mul() {
  TEST_ASSERT_EQUAL_UINT16(SCALE_ONE, scaleMul(SCALE_ONE, SCALE_ONE));
  TEST_ASSERT_EQUAL_UINT16(SCALE_ONE / 2, scaleMul(SCALE_ONE, SCALE_ONE / 2));
  TEST_ASSERT_EQUAL_UINT16(0xFFFF, scaleMul(0xFFFF, 0xFFFF));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_hue_primaries);
  RUN_TEST(test_hue_is_continuous_and_wraps);
  RUN_TEST(test_pipeline_primaries_hit_channel_maxima);
  RUN_TEST(test_level_zero_is_off);
  RUN_TEST(test_output_is_monotonic_in_level);
  RUN_TEST(test_gamma_curve);
  RUN_TEST(test_gamma_reaches_every_dim_pwm_code);
  RUN_TEST(test_channel_scale_clamps_and_keeps_lit_channels_lit);
  RUN_TEST(test_scale_mul);
  return UNITY_END();
}
