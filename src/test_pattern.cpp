#include "test_pattern.h"

#include <Arduino.h>

#include "color.h"
#include "config.h"
#include "pwm.h"

namespace {

constexpr uint32_t TEST_RAMP_MS = 2000;                      // 0 -> full (and back) per half ramp
constexpr uint32_t TEST_CHANNEL_PHASE_MS = 2 * TEST_RAMP_MS;  // one up/down triangle per channel
constexpr uint8_t TEST_CHANNEL_PHASES = 4;                    // R, G, B, all
constexpr uint32_t TEST_HUE_SWEEP_MS = 12000;                 // one turn of the colour wheel
constexpr uint32_t TEST_LEVEL_SWEEP_MS = 8000;                // one up/down level triangle
constexpr uint16_t TEST_LEVEL_SWEEP_HUE = 5461;               // orange: two channels + white balance
constexpr uint32_t HUE_FULL_TURN = 65536;

constexpr uint32_t TEST_CHANNELS_END_MS = TEST_CHANNEL_PHASES * TEST_CHANNEL_PHASE_MS;
constexpr uint32_t TEST_HUE_END_MS = TEST_CHANNELS_END_MS + TEST_HUE_SWEEP_MS;
constexpr uint32_t TEST_CYCLE_MS = TEST_HUE_END_MS + TEST_LEVEL_SWEEP_MS;

// Triangle wave 0 -> Q16_ONE -> 0 over `period` ms.
q16_t triangle(uint32_t t, uint32_t period) {
  const uint32_t half = period / 2;
  const uint32_t x = t < half ? t : period - t;
  return static_cast<q16_t>(x * Q16_ONE / half);
}

}  // namespace

void testPatternRun() {
  const uint32_t t = millis() % TEST_CYCLE_MS;
  if (t < TEST_CHANNELS_END_MS) {
    const uint8_t phase = t / TEST_CHANNEL_PHASE_MS;
    const uint16_t v = gammaToPwm(triangle(t % TEST_CHANNEL_PHASE_MS, TEST_CHANNEL_PHASE_MS));
    pwmSet(phase == 0 || phase == 3 ? v : 0,
           phase == 1 || phase == 3 ? v : 0,
           phase == 2 || phase == 3 ? v : 0);
  } else if (t < TEST_HUE_END_MS) {
    const uint16_t hue = static_cast<uint16_t>((t - TEST_CHANNELS_END_MS) * HUE_FULL_TURN / TEST_HUE_SWEEP_MS);
    const Rgb12 c = computeChannels(hue, Q16_ONE);
    pwmSet(c.r, c.g, c.b);
  } else {
    const Rgb12 c = computeChannels(TEST_LEVEL_SWEEP_HUE, triangle(t - TEST_HUE_END_MS, TEST_LEVEL_SWEEP_MS));
    pwmSet(c.r, c.g, c.b);
  }
}
