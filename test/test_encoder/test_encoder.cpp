// Host tests for the encoder logic: quadrature decoder (quadrature.h) and hue stepping
// (hue_control.h).
#include <unity.h>

#include <initializer_list>

#include "config.h"
#include "hue_control.h"
#include "quadrature.h"

void setUp() {}
void tearDown() {}

// Feeds a sequence of ab = (B << 1) | A states and returns the summed decoder output.
static int feed(QuadratureDecoder& dec, std::initializer_list<uint8_t> states) {
  int sum = 0;
  for (uint8_t ab : states) sum += dec.update(ab);
  return sum;
}

// ---- Quadrature decoder ------------------------------------------------------------------------------

static void test_one_detent_each_direction() {
  QuadratureDecoder dec;
  TEST_ASSERT_EQUAL_INT(1, feed(dec, {3, 1, 0, 2, 3}));
  TEST_ASSERT_EQUAL_INT(-1, feed(dec, {3, 2, 0, 1, 3}));
}

static void test_count_is_emitted_only_back_in_the_detent() {
  QuadratureDecoder dec;
  TEST_ASSERT_EQUAL_INT(0, feed(dec, {1, 0, 2}));
  TEST_ASSERT_EQUAL_INT(1, dec.update(3));
}

static void test_several_detents() {
  QuadratureDecoder dec;
  TEST_ASSERT_EQUAL_INT(3, feed(dec, {1, 0, 2, 3, 1, 0, 2, 3, 1, 0, 2, 3}));
  TEST_ASSERT_EQUAL_INT(-2, feed(dec, {2, 0, 1, 3, 2, 0, 1, 3}));
}

static void test_contact_bounce_gives_exactly_one_count() {
  QuadratureDecoder dec;
  // Every transition chatters a few times, including the return into the detent.
  TEST_ASSERT_EQUAL_INT(1, feed(dec, {1, 3, 1, 3, 1, 0, 1, 0, 2, 0, 2, 3, 2, 3}));
  TEST_ASSERT_EQUAL_INT(-1, feed(dec, {2, 3, 2, 0, 2, 0, 1, 0, 1, 3, 1, 3}));
}

static void test_direction_reversal_half_way_gives_no_count() {
  QuadratureDecoder dec;
  TEST_ASSERT_EQUAL_INT(0, feed(dec, {1, 0, 1, 3}));        // back after half a step
  TEST_ASSERT_EQUAL_INT(0, feed(dec, {1, 0, 2, 0, 1, 3}));  // back after three quarters
  TEST_ASSERT_EQUAL_INT(0, feed(dec, {2, 0, 2, 3}));
  // ... and the next full step in the other direction counts normally.
  TEST_ASSERT_EQUAL_INT(-1, feed(dec, {2, 0, 1, 3}));
}

static void test_reset_returns_to_rest_state() {
  QuadratureDecoder dec;
  feed(dec, {1, 0});  // stuck half-way when the pins were disabled
  dec.reset();
  TEST_ASSERT_EQUAL_INT(1, feed(dec, {3, 1, 0, 2, 3}));
}

// ---- Hue control --------------------------------------------------------------------------------------

static void test_accel_factor_boundaries() {
  TEST_ASSERT_EQUAL_UINT8(ENC_ACCEL_FAST_FACTOR, hueAccelFactor(ENC_ACCEL_FAST_MS - 1));
  TEST_ASSERT_EQUAL_UINT8(ENC_ACCEL_FACTOR, hueAccelFactor(ENC_ACCEL_FAST_MS));
  TEST_ASSERT_EQUAL_UINT8(ENC_ACCEL_FACTOR, hueAccelFactor(ENC_ACCEL_MS - 1));
  TEST_ASSERT_EQUAL_UINT8(1, hueAccelFactor(ENC_ACCEL_MS));
}

static void test_slow_detents_step_one_unit() {
  HueControl hc(10000);
  TEST_ASSERT_TRUE(hc.apply(1, 1000));
  TEST_ASSERT_EQUAL_UINT16(10000 + HUE_STEP_PER_DETENT, hc.hue());
  hc.apply(1, 1100);
  TEST_ASSERT_EQUAL_UINT16(10000 + 2 * HUE_STEP_PER_DETENT, hc.hue());
  hc.apply(-1, 1300);
  TEST_ASSERT_EQUAL_UINT16(10000 + HUE_STEP_PER_DETENT, hc.hue());
}

static void test_fast_detents_accelerate() {
  HueControl hc(0);
  hc.apply(1, 1000);  // first detent: never accelerated
  hc.apply(1, 1040);  // 40 ms -> x2
  hc.apply(1, 1060);  // 20 ms -> x4
  const uint16_t expected = HUE_STEP_PER_DETENT * (1 + ENC_ACCEL_FACTOR + ENC_ACCEL_FAST_FACTOR);
  TEST_ASSERT_EQUAL_UINT16(expected, hc.hue());
}

static void test_batch_of_detents_counts_as_fast() {
  HueControl hc(0);
  hc.apply(3, 5000);  // three detents within one loop pass, after a pause
  const uint16_t expected = HUE_STEP_PER_DETENT * (1 + 2 * ENC_ACCEL_FAST_FACTOR);
  TEST_ASSERT_EQUAL_UINT16(expected, hc.hue());
}

static void test_hue_wraps_both_ways() {
  HueControl hc(1000);
  hc.apply(-1, 0);
  TEST_ASSERT_EQUAL_UINT16(static_cast<uint16_t>(1000 - HUE_STEP_PER_DETENT), hc.hue());
  hc.apply(1, 1000);
  TEST_ASSERT_EQUAL_UINT16(1000, hc.hue());
}

static void test_reset_acceleration_and_millis_wrap() {
  HueControl hc(0);
  hc.apply(1, 0xFFFFFFF0u);
  hc.apply(1, 0x00000010u);  // 32 ms later across the wrap -> x2
  TEST_ASSERT_EQUAL_UINT16(HUE_STEP_PER_DETENT * (1 + ENC_ACCEL_FACTOR), hc.hue());
  hc.resetAcceleration();
  hc.apply(1, 0x00000012u);  // 2 ms later, but after a reset -> x1
  TEST_ASSERT_EQUAL_UINT16(HUE_STEP_PER_DETENT * (2 + ENC_ACCEL_FACTOR), hc.hue());
}

static void test_no_detents_no_change() {
  HueControl hc(1234);
  TEST_ASSERT_FALSE(hc.apply(0, 100));
  TEST_ASSERT_EQUAL_UINT16(1234, hc.hue());
}

// ---- Warm-white mode ----------------------------------------------------------------------------------

static void test_push_toggles_warm_white() {
  ColorMode m;
  TEST_ASSERT_FALSE(m.warmWhite());
  m.togglePressed();
  TEST_ASSERT_TRUE(m.warmWhite());
  m.togglePressed();
  TEST_ASSERT_FALSE(m.warmWhite());
}

static void test_turning_leaves_warm_white_without_moving_the_hue() {
  ColorMode m;
  HueControl hc(12345);
  m.togglePressed();
  // The app's sequence: detents first go to the mode; only unused detents move the hue.
  const int8_t detents = 2;
  if (!m.consumeDetents(detents)) hc.apply(detents, 1000);
  TEST_ASSERT_FALSE(m.warmWhite());
  TEST_ASSERT_EQUAL_UINT16(12345, hc.hue());  // back to the hue shown before warm white
  // Now in hue mode, the next detents move the hue as usual.
  if (!m.consumeDetents(1)) hc.apply(1, 2000);
  TEST_ASSERT_EQUAL_UINT16(12345 + HUE_STEP_PER_DETENT, hc.hue());
}

static void test_no_detents_keep_the_mode() {
  ColorMode m;
  m.togglePressed();
  TEST_ASSERT_FALSE(m.consumeDetents(0));
  TEST_ASSERT_TRUE(m.warmWhite());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_push_toggles_warm_white);
  RUN_TEST(test_turning_leaves_warm_white_without_moving_the_hue);
  RUN_TEST(test_no_detents_keep_the_mode);
  RUN_TEST(test_one_detent_each_direction);
  RUN_TEST(test_count_is_emitted_only_back_in_the_detent);
  RUN_TEST(test_several_detents);
  RUN_TEST(test_contact_bounce_gives_exactly_one_count);
  RUN_TEST(test_direction_reversal_half_way_gives_no_count);
  RUN_TEST(test_reset_returns_to_rest_state);
  RUN_TEST(test_accel_factor_boundaries);
  RUN_TEST(test_slow_detents_step_one_unit);
  RUN_TEST(test_fast_detents_accelerate);
  RUN_TEST(test_batch_of_detents_counts_as_fast);
  RUN_TEST(test_hue_wraps_both_ways);
  RUN_TEST(test_reset_acceleration_and_millis_wrap);
  RUN_TEST(test_no_detents_no_change);
  return UNITY_END();
}
