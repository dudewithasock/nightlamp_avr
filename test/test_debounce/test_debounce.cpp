// Host tests for the input filters (debounce.h).
#include <unity.h>

#include "debounce.h"

void setUp() {}
void tearDown() {}

static void test_retrigger_filter() {
  RetriggerFilter f(50);
  TEST_ASSERT_TRUE(f.accept(1000));    // first edge always counts
  TEST_ASSERT_FALSE(f.accept(1010));
  TEST_ASSERT_FALSE(f.accept(1049));   // rejected edges do not extend the hold-off ...
  TEST_ASSERT_TRUE(f.accept(1050));    // ... so this one, 50 ms after the accepted edge, counts
  TEST_ASSERT_FALSE(f.accept(1099));
}

static void test_retrigger_filter_reset() {
  RetriggerFilter f(50);
  TEST_ASSERT_TRUE(f.accept(1000));
  f.reset();
  TEST_ASSERT_TRUE(f.accept(1001));    // e.g. first touch after power-down, millis() barely moved
  TEST_ASSERT_FALSE(f.accept(1002));
}

static void test_retrigger_filter_wraparound() {
  RetriggerFilter f(50);
  TEST_ASSERT_TRUE(f.accept(0xFFFFFFF0u));
  TEST_ASSERT_FALSE(f.accept(0x00000010u));  // 32 ms later
  TEST_ASSERT_TRUE(f.accept(0x00000022u));   // 50 ms later
}

// ---- ButtonDebouncer ------------------------------------------------------------------------------

// Runs the debouncer over a 1 ms timeline. `down(t)` gives the pin state, `edge(t)` whether the ISR
// latched a press edge at t. Returns the times at which a press was reported.
template <typename Down, typename Edge>
static int countPresses(ButtonDebouncer& b, uint32_t from, uint32_t to, Down down, Edge edge,
                        uint32_t* firstPressAt = nullptr) {
  int presses = 0;
  for (uint32_t t = from; t < to; ++t) {
    if (b.update(edge(t), down(t), t)) {
      if (presses == 0 && firstPressAt) *firstPressAt = t;
      ++presses;
    }
  }
  return presses;
}

static void test_clean_press_counts_after_debounce_time() {
  ButtonDebouncer b(20);
  uint32_t at = 0;
  const int n = countPresses(
      b, 0, 200, [](uint32_t t) { return t >= 50 && t < 150; }, [](uint32_t t) { return t == 50; }, &at);
  TEST_ASSERT_EQUAL_INT(1, n);
  TEST_ASSERT_EQUAL_UINT32(70, at);
}

static void test_bouncy_press_and_release_count_once() {
  ButtonDebouncer b(20);
  // Press bounces between 50 and 58 ms, release bounces between 300 and 306 ms.
  auto down = [](uint32_t t) {
    if (t < 50) return false;
    if (t < 58) return (t % 2) == 0;
    if (t < 300) return true;
    if (t < 306) return (t % 2) == 0;
    return false;
  };
  auto edge = [&](uint32_t t) { return t >= 50 && down(t) && !down(t - 1); };  // falling edges
  uint32_t at = 0;
  TEST_ASSERT_EQUAL_INT(1, countPresses(b, 0, 500, down, edge, &at));
  TEST_ASSERT_TRUE(at >= 58 + 20 - 2);  // counted only after the bouncing settled
}

static void test_holding_the_button_does_not_repeat() {
  ButtonDebouncer b(20);
  const int n = countPresses(
      b, 0, 10000, [](uint32_t t) { return t >= 10; }, [](uint32_t t) { return t == 10; });
  TEST_ASSERT_EQUAL_INT(1, n);
}

static void test_short_glitch_is_ignored() {
  ButtonDebouncer b(20);
  const int n = countPresses(
      b, 0, 200, [](uint32_t t) { return t >= 50 && t < 55; }, [](uint32_t t) { return t == 50; });
  TEST_ASSERT_EQUAL_INT(0, n);
}

static void test_two_separate_presses() {
  ButtonDebouncer b(20);
  auto down = [](uint32_t t) { return (t >= 10 && t < 100) || (t >= 200 && t < 300); };
  auto edge = [](uint32_t t) { return t == 10 || t == 200; };
  TEST_ASSERT_EQUAL_INT(2, countPresses(b, 0, 400, down, edge));
}

static void test_level_without_edge_does_not_count() {
  // Button already held when the lamp switched on (edge discarded while off): no press.
  ButtonDebouncer b(20);
  const int n = countPresses(b, 0, 500, [](uint32_t) { return true; }, [](uint32_t) { return false; });
  TEST_ASSERT_EQUAL_INT(0, n);
}

// ---- LevelDebouncer -------------------------------------------------------------------------------

static void test_level_debouncer() {
  LevelDebouncer d(3);
  d.reset(false);
  TEST_ASSERT_FALSE(d.update(true));
  TEST_ASSERT_FALSE(d.update(true));
  TEST_ASSERT_FALSE(d.update(false));  // bounce: the run starts over
  TEST_ASSERT_FALSE(d.update(true));
  TEST_ASSERT_FALSE(d.update(true));
  TEST_ASSERT_FALSE(d.state());
  TEST_ASSERT_TRUE(d.update(true));    // third equal reading in a row
  TEST_ASSERT_TRUE(d.state());
  TEST_ASSERT_FALSE(d.update(true));   // no change, no event
}

static void test_level_debouncer_reset() {
  LevelDebouncer d(3);
  d.reset(true);
  TEST_ASSERT_TRUE(d.state());
  TEST_ASSERT_FALSE(d.update(true));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_level_debouncer);
  RUN_TEST(test_level_debouncer_reset);
  RUN_TEST(test_retrigger_filter);
  RUN_TEST(test_retrigger_filter_reset);
  RUN_TEST(test_retrigger_filter_wraparound);
  RUN_TEST(test_clean_press_counts_after_debounce_time);
  RUN_TEST(test_bouncy_press_and_release_count_once);
  RUN_TEST(test_holding_the_button_does_not_repeat);
  RUN_TEST(test_short_glitch_is_ignored);
  RUN_TEST(test_two_separate_presses);
  RUN_TEST(test_level_without_edge_does_not_count);
  return UNITY_END();
}
