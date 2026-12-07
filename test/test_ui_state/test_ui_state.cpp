// Host tests for the on/off/stage state machine (ui_state.h).
#include <unity.h>

#include "config.h"
#include "ui_state.h"

void setUp() {}
void tearDown() {}

static void test_starts_off() {
  UiState ui;
  TEST_ASSERT_FALSE(ui.isOn());
  TEST_ASSERT_EQUAL_UINT8(0, ui.stage());
  TEST_ASSERT_EQUAL_UINT16(0, ui.level());
}

static void test_touch_turns_on_at_lowest_stage() {
  UiState ui;
  TEST_ASSERT_EQUAL(UiEvent::TurnedOn, ui.touch(1000));
  TEST_ASSERT_TRUE(ui.isOn());
  TEST_ASSERT_EQUAL_UINT8(1, ui.stage());
  TEST_ASSERT_EQUAL_UINT16(STAGE_LEVELS[0], ui.level());
}

static void test_quick_touches_cycle_stages_and_wrap() {
  UiState ui;
  ui.touch(0);
  TEST_ASSERT_EQUAL(UiEvent::NextStage, ui.touch(500));
  TEST_ASSERT_EQUAL_UINT8(2, ui.stage());
  TEST_ASSERT_EQUAL(UiEvent::NextStage, ui.touch(1499));  // 999 ms after the previous touch
  TEST_ASSERT_EQUAL_UINT8(3, ui.stage());
  TEST_ASSERT_EQUAL_UINT16(STAGE_LEVELS[2], ui.level());
  TEST_ASSERT_EQUAL(UiEvent::NextStage, ui.touch(2000));
  TEST_ASSERT_EQUAL_UINT8(1, ui.stage());  // wraps after the last stage
}

static void test_window_is_measured_from_previous_touch() {
  UiState ui;
  ui.touch(0);
  ui.touch(900);   // stage 2
  ui.touch(1800);  // 1800 ms after switching on, but only 900 ms after the previous touch
  TEST_ASSERT_EQUAL_UINT8(3, ui.stage());
}

static void test_touch_after_pause_turns_off() {
  UiState ui;
  ui.touch(0);
  TEST_ASSERT_EQUAL(UiEvent::TurnedOff, ui.touch(1001));
  TEST_ASSERT_FALSE(ui.isOn());
  TEST_ASSERT_EQUAL_UINT16(0, ui.level());
}

static void test_exactly_the_window_counts_as_pause() {
  UiState ui;
  ui.touch(0);
  TEST_ASSERT_EQUAL(UiEvent::NextStage, ui.touch(STAGE_WINDOW_MS - 1));
  TEST_ASSERT_EQUAL(UiEvent::TurnedOff, ui.touch(2 * STAGE_WINDOW_MS - 1));
}

static void test_millis_wraparound() {
  UiState ui;
  ui.touch(0xFFFFFE00u);
  TEST_ASSERT_EQUAL(UiEvent::NextStage, ui.touch(0x00000100u));  // 512 ms later, across the wrap
  TEST_ASSERT_EQUAL_UINT8(2, ui.stage());
  TEST_ASSERT_EQUAL(UiEvent::TurnedOff, ui.touch(0x00000100u + STAGE_WINDOW_MS));

  UiState ui2;
  ui2.touch(0xFFFFFF00u);
  TEST_ASSERT_EQUAL(UiEvent::TurnedOff, ui2.touch(0x00000400u));  // 1280 ms later
}

static void test_touch_turns_off_hook() {
  UiState ui;
  ui.touch(0);
  ui.setTouchTurnsOff(true);
  TEST_ASSERT_EQUAL(UiEvent::TurnedOff, ui.touch(10));  // quick touch, but the hook wins
  // The hook belongs to that session only.
  ui.touch(5000);
  TEST_ASSERT_EQUAL(UiEvent::NextStage, ui.touch(5100));
}

static void test_turn_off_from_outside() {
  UiState ui;
  TEST_ASSERT_EQUAL(UiEvent::None, ui.turnOff());
  ui.touch(0);
  TEST_ASSERT_EQUAL(UiEvent::TurnedOff, ui.turnOff());
  TEST_ASSERT_FALSE(ui.isOn());
  // The next touch starts a fresh session at stage 1, whatever the timing.
  TEST_ASSERT_EQUAL(UiEvent::TurnedOn, ui.touch(5));
  TEST_ASSERT_EQUAL_UINT8(1, ui.stage());
}

static void test_level_multipliers() {
  UiState ui;
  ui.touch(0);
  ui.touch(100);
  ui.touch(200);  // stage 3 = 100 %
  ui.setMasterLevel(q16FromPercent(50));
  TEST_ASSERT_UINT16_WITHIN(2, q16FromPercent(50), ui.level());
  ui.setFadeFactor(q16FromPercent(50));
  TEST_ASSERT_UINT16_WITHIN(2, q16FromPercent(25), ui.level());

  // Fade factor is reset when the lamp goes off, the master level is kept.
  ui.turnOff();
  ui.touch(10000);
  ui.touch(10100);
  ui.touch(10200);
  TEST_ASSERT_UINT16_WITHIN(2, q16FromPercent(50), ui.level());
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_starts_off);
  RUN_TEST(test_touch_turns_on_at_lowest_stage);
  RUN_TEST(test_quick_touches_cycle_stages_and_wrap);
  RUN_TEST(test_window_is_measured_from_previous_touch);
  RUN_TEST(test_touch_after_pause_turns_off);
  RUN_TEST(test_exactly_the_window_counts_as_pause);
  RUN_TEST(test_millis_wraparound);
  RUN_TEST(test_touch_turns_off_hook);
  RUN_TEST(test_turn_off_from_outside);
  RUN_TEST(test_level_multipliers);
  return UNITY_END();
}
