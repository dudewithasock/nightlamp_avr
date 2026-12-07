// Host tests for the on/off/stage state machine (ui_state.h).
#include <unity.h>

#include "color.h"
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
  TEST_ASSERT_EQUAL_UINT16(STAGE_LEVELS[0], ui.stageLevel());
  TEST_ASSERT_EQUAL_UINT16(composeLevel(STAGE_LEVELS[0], Q16_ONE, Q16_ONE), ui.level());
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
  const q16_t half = q16FromPercent(50);
  ui.setMasterLevel(half);
  TEST_ASSERT_EQUAL_UINT16(composeLevel(Q16_ONE, half, Q16_ONE), ui.level());
  ui.setFadeFactor(half);
  TEST_ASSERT_EQUAL_UINT16(composeLevel(Q16_ONE, half, half), ui.level());

  // Fade factor is reset when the lamp goes off, the master level is kept.
  ui.turnOff();
  ui.touch(10000);
  ui.touch(10100);
  ui.touch(10200);
  TEST_ASSERT_EQUAL_UINT16(composeLevel(Q16_ONE, half, Q16_ONE), ui.level());
}

static void test_compose_level() {
  TEST_ASSERT_EQUAL_UINT16(Q16_ONE, composeLevel(Q16_ONE, Q16_ONE, Q16_ONE));
  TEST_ASSERT_EQUAL_UINT16(0, composeLevel(Q16_ONE, Q16_ONE, 0));  // sunset ends dark
  TEST_ASSERT_EQUAL_UINT16(LEVEL_FLOOR, composeLevel(0, 0, Q16_ONE));
  // Monotonic in every argument.
  for (uint32_t a = 0; a <= 0xFFFF; a += 4369) {
    for (uint32_t b = 0; b + 4369 <= 0xFFFF; b += 4369) {
      TEST_ASSERT_TRUE(composeLevel(a, b + 4369, Q16_ONE) >= composeLevel(a, b, Q16_ONE));
      TEST_ASSERT_TRUE(composeLevel(b + 4369, a, Q16_ONE) >= composeLevel(b, a, Q16_ONE));
      TEST_ASSERT_TRUE(composeLevel(Q16_ONE, a, b + 4369) >= composeLevel(Q16_ONE, a, b));
    }
  }
}

static void test_dimmest_setting_is_still_visible() {
  // Lowest stage with the pot at its minimum: every primary must still light its channel.
  const q16_t level = composeLevel(STAGE_LEVELS[0], POT_MIN_LEVEL, Q16_ONE);
  TEST_ASSERT_TRUE(computeChannels(HUE_RED, level).r >= 1);
  TEST_ASSERT_TRUE(computeChannels(HUE_GREEN, level).g >= 1);
  TEST_ASSERT_TRUE(computeChannels(HUE_BLUE, level).b >= 1);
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
  RUN_TEST(test_compose_level);
  RUN_TEST(test_dimmest_setting_is_still_visible);
  return UNITY_END();
}
