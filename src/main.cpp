// Night lamp firmware - entry point.
//
// megaTinyCore's main() runs init() (clock, ADC, TCA0 split mode, millis on TCB1), then setup()
// once and loop() forever. setup() first undoes what we do not want from init().

#include <Arduino.h>

#include "config.h"
#include "power.h"
#include "pwm.h"

#if defined(TEST_PWM)
// =====================================================================================================
// Bench test pattern (env:test_pwm): ramps red, green, blue one after another, then all three
// together, forever. Lets you check the PWM wiring, the polarity and low-level flicker on the scope
// or by eye. Not part of the lamp firmware.
// =====================================================================================================
namespace {

constexpr uint32_t TEST_RAMP_MS = 2000;                  // 0 -> full (and full -> 0) per ramp
constexpr uint32_t TEST_STEP_MS = 2 * TEST_RAMP_MS;      // one up/down triangle
constexpr uint8_t TEST_STEPS = 4;                        // R, G, B, all

// Triangle 0 -> PWM_MAX -> 0 over TEST_STEP_MS, squared so that it spends more time in the dim
// range where flicker and quantisation would show (a rough stand-in for gamma correction).
uint16_t testRamp(uint32_t t) {
  const uint32_t x = t < TEST_RAMP_MS ? t : TEST_STEP_MS - t;     // 0..TEST_RAMP_MS
  const uint32_t lin = x * PWM_MAX / TEST_RAMP_MS;                // 0..PWM_MAX
  return static_cast<uint16_t>(lin * lin / PWM_MAX);
}

void testPatternLoop() {
  const uint32_t now = millis();
  const uint8_t step = (now / TEST_STEP_MS) % TEST_STEPS;
  const uint16_t v = testRamp(now % TEST_STEP_MS);
  pwmSet(step == 0 || step == 3 ? v : 0,
         step == 1 || step == 3 ? v : 0,
         step == 2 || step == 3 ? v : 0);
}

}  // namespace
#endif  // TEST_PWM

void setup() {
  powerInitLowPower();
  pwmInit();
#if defined(TEST_PWM)
  pwmEnable();
#endif
}

void loop() {
#if defined(TEST_PWM)
  testPatternLoop();
#endif
}
