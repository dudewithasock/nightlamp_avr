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

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_retrigger_filter);
  RUN_TEST(test_retrigger_filter_reset);
  RUN_TEST(test_retrigger_filter_wraparound);
  return UNITY_END();
}
