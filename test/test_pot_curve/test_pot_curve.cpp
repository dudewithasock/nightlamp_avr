// Host tests for the brightness pot processing (pot_curve.h).
#include <unity.h>

#include <cstdlib>

#include "config.h"
#include "pot_curve.h"

void setUp() {}
void tearDown() {}

static void test_mapping_end_points() {
  TEST_ASSERT_EQUAL_UINT16(POT_MIN_LEVEL, potLevelFromRaw(0));
  TEST_ASSERT_EQUAL_UINT16(POT_MIN_LEVEL, potLevelFromRaw(POT_END_DEADZONE_COUNTS));
  TEST_ASSERT_EQUAL_UINT16(Q16_ONE, potLevelFromRaw(4095));
  TEST_ASSERT_EQUAL_UINT16(Q16_ONE, potLevelFromRaw(4095 - POT_END_DEADZONE_COUNTS));
  TEST_ASSERT_EQUAL_UINT16(Q16_ONE, potLevelFromRaw(0xFFFF));  // out-of-range input is clamped
}

static void test_mapping_is_monotonic_and_never_below_min() {
  q16_t prev = 0;
  for (uint16_t raw = 0; raw <= 4095; ++raw) {
    const q16_t level = potLevelFromRaw(raw);
    TEST_ASSERT_TRUE(level >= prev);
    TEST_ASSERT_TRUE(level >= POT_MIN_LEVEL);
    prev = level;
  }
}

static void test_mapping_gives_more_resolution_at_the_low_end() {
  // With an exponent > 1, mid travel is below the linear mid point between min and max.
  const q16_t mid = potLevelFromRaw(2048);
  const q16_t linearMid = POT_MIN_LEVEL + (Q16_ONE - POT_MIN_LEVEL) / 2;
  if (POT_CURVE_EXPONENT > 1.0) {
    TEST_ASSERT_TRUE(mid < linearMid);
  }
}

static void test_filter_ignores_noise_below_hysteresis() {
  PotFilter f;
  f.reset(2000);
  for (int i = 0; i < 200; ++i) {
    const uint16_t noisy = 2000 + ((i & 1) ? POT_HYSTERESIS_COUNTS : -static_cast<int>(POT_HYSTERESIS_COUNTS));
    TEST_ASSERT_FALSE(f.update(noisy));
    TEST_ASSERT_EQUAL_UINT16(2000, f.value());
  }
}

static void test_filter_tracks_a_moving_knob_in_small_steps() {
  PotFilter f;
  f.reset(1000);
  uint16_t prev = f.value();
  for (uint16_t raw = 1000; raw <= 3000; raw += 4) {  // knob turned slowly upwards
    f.update(raw);
    TEST_ASSERT_TRUE(f.value() >= prev);
    TEST_ASSERT_TRUE(f.value() - prev <= 8);  // no jumps by a whole hysteresis band
    prev = f.value();
  }
  for (int i = 0; i < 50; ++i) f.update(3000);  // settle
  // Backlash hysteresis: the output trails the knob by at most the hysteresis.
  TEST_ASSERT_TRUE(std::abs(3000 - static_cast<int>(f.value())) <= POT_HYSTERESIS_COUNTS);
}

static void test_filter_reaches_both_ends_through_dead_zones() {
  PotFilter f;
  f.reset(2000);
  for (int i = 0; i < 100; ++i) f.update(0);
  TEST_ASSERT_EQUAL_UINT16(POT_MIN_LEVEL, potLevelFromRaw(f.value()));
  for (int i = 0; i < 100; ++i) f.update(4095);
  TEST_ASSERT_EQUAL_UINT16(Q16_ONE, potLevelFromRaw(f.value()));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_mapping_end_points);
  RUN_TEST(test_mapping_is_monotonic_and_never_below_min);
  RUN_TEST(test_mapping_gives_more_resolution_at_the_low_end);
  RUN_TEST(test_filter_ignores_noise_below_hysteresis);
  RUN_TEST(test_filter_tracks_a_moving_knob_in_small_steps);
  RUN_TEST(test_filter_reaches_both_ends_through_dead_zones);
  return UNITY_END();
}
