// Host tests for the sunset fade maths (sunset.h).
#include <unity.h>

#include <cstdlib>

#include "config.h"
#include "sunset.h"

void setUp() {}
void tearDown() {}

static constexpr uint32_t MIN_MS = 60UL * 1000UL;

static void test_inactive_fade_is_neutral() {
  Fade f;
  TEST_ASSERT_FALSE(f.active());
  TEST_ASSERT_EQUAL_UINT16(Q16_ONE, f.factor(12345));
  TEST_ASSERT_FALSE(f.finished(12345));
}

static void test_start_mid_and_end() {
  const uint32_t durations[] = {2000, 5 * MIN_MS, 60 * MIN_MS};
  for (uint32_t d : durations) {
    Fade f;
    f.start(1000, Q16_ONE, d);
    TEST_ASSERT_EQUAL_UINT16(Q16_ONE, f.factor(1000));
    TEST_ASSERT_UINT16_WITHIN(64, Q16_ONE / 2, f.factor(1000 + d / 2));
    TEST_ASSERT_FALSE(f.finished(1000 + d - 1));
    TEST_ASSERT_EQUAL_UINT16(0, f.factor(1000 + d));
    TEST_ASSERT_TRUE(f.finished(1000 + d));
    TEST_ASSERT_EQUAL_UINT16(0, f.factor(1000 + d + 50000));
  }
}

static void test_starts_from_given_level() {
  Fade f;
  f.start(0, 30000, 10000);
  TEST_ASSERT_EQUAL_UINT16(30000, f.factor(0));
  TEST_ASSERT_UINT16_WITHIN(2, 15000, f.factor(5000));
}

static void test_60_min_fade_is_monotonic_without_steps() {
  // Sampled every 10 ms (the output is refreshed far more often than that): never increases, and
  // no step is larger than a couple of Q16 LSB, i.e. far below one PWM count at any level.
  Fade f;
  f.start(0, Q16_ONE, 60 * MIN_MS);
  q16_t prev = f.factor(0);
  for (uint32_t t = 10; t <= 60 * MIN_MS; t += 10) {
    const q16_t now = f.factor(t);
    TEST_ASSERT_TRUE(now <= prev);
    TEST_ASSERT_TRUE(prev - now <= 2);
    prev = now;
  }
  TEST_ASSERT_EQUAL_UINT16(0, prev);
}

static void test_final_seconds_glide_to_zero() {
  // The last second of a 5 min fade still has many distinct values on the way down to 0.
  Fade f;
  f.start(0, Q16_ONE, 5 * MIN_MS);
  int distinct = 0;
  q16_t prev = f.factor(5 * MIN_MS - 1000);
  TEST_ASSERT_TRUE(prev > 0 && prev < 300);
  for (uint32_t t = 5 * MIN_MS - 999; t <= 5 * MIN_MS; ++t) {
    const q16_t now = f.factor(t);
    if (now != prev) ++distinct;
    prev = now;
  }
  TEST_ASSERT_TRUE(distinct > 100);
  TEST_ASSERT_EQUAL_UINT16(0, prev);
}

static void test_restart_continues_without_jump() {
  Fade f;
  f.start(0, Q16_ONE, 10000);
  const q16_t atRestart = f.factor(4000);
  f.start(4000, f.factor(4000), 10000);  // button pressed again
  TEST_ASSERT_EQUAL_UINT16(atRestart, f.factor(4000));
  TEST_ASSERT_UINT16_WITHIN(2, atRestart / 2, f.factor(9000));
  TEST_ASSERT_FALSE(f.finished(13999));
  TEST_ASSERT_TRUE(f.finished(14000));
}

static void test_millis_wraparound() {
  Fade f;
  const uint32_t start = 0xFFFFF000u;  // wraps 4096 ms after the start
  f.start(start, Q16_ONE, 10000);
  TEST_ASSERT_UINT16_WITHIN(64, Q16_ONE / 2, f.factor(start + 5000));  // = 0x00000388
  TEST_ASSERT_FALSE(f.finished(start + 9999));
  TEST_ASSERT_TRUE(f.finished(start + 10000));
  TEST_ASSERT_EQUAL_UINT16(0, f.factor(start + 10000));
}

static void test_zero_duration_and_cancel() {
  Fade f;
  f.start(100, Q16_ONE, 0);
  TEST_ASSERT_EQUAL_UINT16(0, f.factor(100));
  TEST_ASSERT_TRUE(f.finished(100));
  f.cancel();
  TEST_ASSERT_FALSE(f.active());
  TEST_ASSERT_EQUAL_UINT16(Q16_ONE, f.factor(200));
}

static void test_hue_shift_towards_red() {
  const uint16_t max = 5461;
  // No shift at the start of the fade, full shift at its end.
  TEST_ASSERT_EQUAL_UINT16(20000, shiftHueTowardsRed(20000, max, Q16_ONE));
  TEST_ASSERT_EQUAL_UINT16(20000 - max, shiftHueTowardsRed(20000, max, 0));
  // Upper half of the wheel moves up towards 65536.
  TEST_ASSERT_EQUAL_UINT16(50000 + max, shiftHueTowardsRed(50000, max, 0));
  // Close to red: stop at red, never overshoot to the other side.
  TEST_ASSERT_EQUAL_UINT16(0, shiftHueTowardsRed(1000, max, 0));
  TEST_ASSERT_EQUAL_UINT16(0, shiftHueTowardsRed(65000, max, 0));
  TEST_ASSERT_EQUAL_UINT16(0, shiftHueTowardsRed(0, max, 0));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_inactive_fade_is_neutral);
  RUN_TEST(test_start_mid_and_end);
  RUN_TEST(test_starts_from_given_level);
  RUN_TEST(test_60_min_fade_is_monotonic_without_steps);
  RUN_TEST(test_final_seconds_glide_to_zero);
  RUN_TEST(test_restart_continues_without_jump);
  RUN_TEST(test_millis_wraparound);
  RUN_TEST(test_zero_duration_and_cancel);
  RUN_TEST(test_hue_shift_towards_red);
  return UNITY_END();
}
