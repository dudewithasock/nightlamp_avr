// Host tests for the battery monitor / low-battery lockout (battery.h).
#include <unity.h>

#include "battery.h"
#include "config.h"

void setUp() {}
void tearDown() {}

static constexpr uint16_t LOW = LOW_BATT_CUTOFF_MV - 100;
static constexpr uint16_t MID = (LOW_BATT_CUTOFF_MV + LOW_BATT_RESUME_MV) / 2;
static constexpr uint16_t GOOD = LOW_BATT_RESUME_MV + 300;

static void test_neutral_before_first_reading() {
  BatteryMonitor b;
  TEST_ASSERT_EQUAL_UINT16(V_DESIGN_MV, b.vddMv());
  TEST_ASSERT_FALSE(b.lockedOut());
}

static void test_restart_jumps_to_reading() {
  BatteryMonitor b;
  b.restart(4123, false);
  TEST_ASSERT_EQUAL_UINT16(4123, b.vddMv());
}

static void test_filter_converges() {
  BatteryMonitor b;
  b.restart(4000, false);
  b.update(3800, false);
  TEST_ASSERT_TRUE(b.vddMv() < 4000 && b.vddMv() > 3800);  // smoothed, not jumped
  for (int i = 0; i < 40; ++i) b.update(3800, false);
  TEST_ASSERT_UINT16_WITHIN(1, 3800, b.vddMv());
}

static void test_locks_after_consecutive_low_readings() {
  BatteryMonitor b;
  b.restart(LOW, false);  // counts as the first low reading
  for (uint8_t i = 1; i < LOW_BATT_CONSECUTIVE; ++i) {
    TEST_ASSERT_FALSE(b.lockedOut());
    b.update(LOW, false);
  }
  TEST_ASSERT_TRUE(b.lockedOut());
}

static void test_a_good_reading_resets_the_count() {
  BatteryMonitor b;
  b.restart(LOW, false);
  for (uint8_t i = 2; i < LOW_BATT_CONSECUTIVE; ++i) b.update(LOW, false);
  b.restart(GOOD, false);  // e.g. load removed
  b.restart(LOW, false);
  for (uint8_t i = 2; i < LOW_BATT_CONSECUTIVE; ++i) b.update(LOW, false);
  TEST_ASSERT_FALSE(b.lockedOut());
}

static void test_hysteresis_until_resume_voltage() {
  BatteryMonitor b;
  b.restart(LOW, false);
  for (uint8_t i = 1; i < LOW_BATT_CONSECUTIVE; ++i) b.update(LOW, false);
  TEST_ASSERT_TRUE(b.lockedOut());
  b.restart(MID, false);  // above the cutoff, below resume: stays locked
  TEST_ASSERT_TRUE(b.lockedOut());
  b.restart(LOW_BATT_RESUME_MV, false);
  TEST_ASSERT_FALSE(b.lockedOut());
}

static void test_usb_overrides_lockout() {
  BatteryMonitor b;
  for (uint8_t i = 0; i < 2 * LOW_BATT_CONSECUTIVE; ++i) b.update(LOW, true);
  TEST_ASSERT_FALSE(b.lockedOut());  // never locks while on USB

  b.restart(LOW, false);
  for (uint8_t i = 1; i < LOW_BATT_CONSECUTIVE; ++i) b.update(LOW, false);
  TEST_ASSERT_TRUE(b.lockedOut());
  b.restart(LOW, true);  // USB plugged in: usable again at once
  TEST_ASSERT_FALSE(b.lockedOut());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_neutral_before_first_reading);
  RUN_TEST(test_restart_jumps_to_reading);
  RUN_TEST(test_filter_converges);
  RUN_TEST(test_locks_after_consecutive_low_readings);
  RUN_TEST(test_a_good_reading_resets_the_count);
  RUN_TEST(test_hysteresis_until_resume_voltage);
  RUN_TEST(test_usb_overrides_lockout);
  return UNITY_END();
}
