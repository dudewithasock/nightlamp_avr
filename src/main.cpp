// Night lamp firmware - entry point.
//
// megaTinyCore's main() runs init() (clock, ADC, TCA0 split mode, millis on TCB1), then setup()
// once and loop() forever. setup() first undoes what we do not want from init().

#include <Arduino.h>

#include "buttons.h"
#include "color.h"
#include "config.h"
#include "debug.h"
#include "dip.h"
#include "encoder.h"
#include "hue_control.h"
#include "pot.h"
#include "power.h"
#include "pwm.h"
#include "storage.h"
#include "sunset.h"
#include "touch.h"
#include "ui_state.h"

#if defined(TEST_PWM)
// =====================================================================================================
// Bench test pattern (env:test_pwm), repeating forever:
//   1. red, green, blue, then all three: each ramps up and down through the gamma curve only
//      (no white balance) -> checks wiring, polarity and flicker at the dim end
//   2. a slow hue sweep at full level -> should look like a smooth colour wheel
//   3. a level sweep on one hue -> should look like an even brightness ramp (gamma check)
// Not part of the lamp firmware.
// =====================================================================================================
namespace {

constexpr uint32_t TEST_RAMP_MS = 2000;                      // 0 -> full (and back) per half ramp
constexpr uint32_t TEST_CHANNEL_PHASE_MS = 2 * TEST_RAMP_MS;  // one up/down triangle per channel
constexpr uint8_t TEST_CHANNEL_PHASES = 4;                    // R, G, B, all
constexpr uint32_t TEST_HUE_SWEEP_MS = 12000;                 // one turn of the colour wheel
constexpr uint32_t TEST_LEVEL_SWEEP_MS = 8000;                // one up/down level triangle
constexpr uint16_t TEST_LEVEL_SWEEP_HUE = 5461;               // orange: two channels + white balance

constexpr uint32_t TEST_CHANNELS_END_MS = TEST_CHANNEL_PHASES * TEST_CHANNEL_PHASE_MS;
constexpr uint32_t TEST_HUE_END_MS = TEST_CHANNELS_END_MS + TEST_HUE_SWEEP_MS;
constexpr uint32_t TEST_CYCLE_MS = TEST_HUE_END_MS + TEST_LEVEL_SWEEP_MS;

// Triangle wave 0 -> Q16_ONE -> 0 over `period` ms.
q16_t triangle(uint32_t t, uint32_t period) {
  const uint32_t half = period / 2;
  const uint32_t x = t < half ? t : period - t;
  return static_cast<q16_t>(x * Q16_ONE / half);
}

void testPatternLoop() {
  const uint32_t t = millis() % TEST_CYCLE_MS;
  if (t < TEST_CHANNELS_END_MS) {
    const uint8_t phase = t / TEST_CHANNEL_PHASE_MS;
    const uint16_t v = gammaToPwm(triangle(t % TEST_CHANNEL_PHASE_MS, TEST_CHANNEL_PHASE_MS));
    pwmSet(phase == 0 || phase == 3 ? v : 0,
           phase == 1 || phase == 3 ? v : 0,
           phase == 2 || phase == 3 ? v : 0);
  } else if (t < TEST_HUE_END_MS) {
    const uint16_t hue = static_cast<uint16_t>((t - TEST_CHANNELS_END_MS) * 65536 / TEST_HUE_SWEEP_MS);
    const Rgb12 c = computeChannels(hue, Q16_ONE);
    pwmSet(c.r, c.g, c.b);
  } else {
    const Rgb12 c = computeChannels(TEST_LEVEL_SWEEP_HUE, triangle(t - TEST_HUE_END_MS, TEST_LEVEL_SWEEP_MS));
    pwmSet(c.r, c.g, c.b);
  }
}

}  // namespace
#endif  // TEST_PWM

// =====================================================================================================
// Lamp application: glue between the drivers and the pure-logic modules.
// =====================================================================================================
namespace {

UiState g_ui;
HueControl g_hue(DEFAULT_HUE);
SavePolicy g_savePolicy;
Fade g_fade;  // sunset fade

void saveSettings() {
  storageSave(Settings{g_hue.hue(), 0});
  g_savePolicy.saved();
}

// Restore everything the lit lamp needs (after a wake from power-down, everything is in its
// standby state, see power.cpp).
void onLampOn() {
  potEnable();  // read the knob before the first frame
  g_ui.setMasterLevel(potLevel());
  encoderEnable();
  g_hue.resetAcceleration();
  pwmEnable();
  DEBUG_LOG("on, hue %u\n", g_hue.hue());
}

// The hardware side of "off" is done by powerStandby() in the same loop pass.
void onLampOff() {
  pwmOff();  // dark right now, not only once the loop reaches the standby code
  g_fade.cancel();  // UiState drops its fade factor and touch rule by itself
  if (g_savePolicy.flushNeeded()) saveSettings();  // also covers the end of a sunset fade
  DEBUG_LOG("off\n");
}

void onUiEvent(UiEvent ev) {
  switch (ev) {
    case UiEvent::TurnedOn:
      onLampOn();
      break;
    case UiEvent::TurnedOff:
      onLampOff();
      break;
    case UiEvent::NextStage:
    case UiEvent::None:
      break;
  }
}

// Sunset button: fade from the current brightness to off over the DIP-selected duration.
// Pressed again during the fade: start over from the current brightness (no jump).
void startSunset(uint32_t now) {
  const uint8_t dip = dipRead();
  g_fade.start(now, g_fade.factor(now), SUNSET_DURATION_MS[dip]);
  g_ui.setTouchTurnsOff(true);  // a touch now ends the fade and switches off at once
  DEBUG_LOG("sunset, dip %u\n", dip);
}

void serviceFade(uint32_t now) {
  if (!g_fade.active()) return;
  if (g_fade.finished(now)) {
    onUiEvent(g_ui.turnOff());
    return;
  }
  g_ui.setFadeFactor(g_fade.factor(now));
}

uint16_t displayHue(uint32_t now) {
  uint16_t hue = g_hue.hue();
#if SUNSET_RED_SHIFT
  if (g_fade.active()) hue = shiftHueTowardsRed(hue, SUNSET_RED_SHIFT_MAX, g_fade.factor(now));
#else
  (void)now;
#endif
  return hue;
}

void updateOutput(uint32_t now) {
  const Rgb12 c = computeChannels(displayHue(now), g_ui.level());
  pwmSet(c.r, c.g, c.b);
}

void lampLoop() {
  const uint32_t now = millis();
  if (touchTakeEvent(now)) {
    onUiEvent(g_ui.touch(now));
  }

  if (!g_ui.isOn()) {
    buttonsDiscardEvents();  // the sunset button has no function while the lamp is off
    powerStandby();          // power-down until touch or button; returns after the wake-up
    return;
  }

  if (sunsetButtonTakePress(now)) startSunset(now);
  serviceFade(now);
  if (!g_ui.isOn()) return;  // the fade has just ended: standby on the next pass

  // Pot and encoder keep working during a fade: the fade factor multiplies their result.
  if (potService(now)) g_ui.setMasterLevel(potLevel());
  if (g_hue.apply(encoderTakeDetents(), now)) g_savePolicy.noteChange(now);
  if (g_savePolicy.due(now)) saveSettings();
  updateOutput(now);

  powerIdle();  // until the next interrupt, at most until the next 1 ms millis tick
}

}  // namespace

void setup() {
  powerInitLowPower();
  pwmInit();
  DEBUG_INIT();
#if defined(TEST_PWM)
  pwmEnable();
#else
  // RAM survives power-down, so the settings only need to be read at power-on/reset.
  Settings settings;
  storageLoad(&settings);
  g_hue.setHue(settings.hue);

  touchInit();
  buttonsInit();
  dipInit();
  potInit();
  encoderInit();
  DEBUG_LOG("nightlamp up, hue %u\n", settings.hue);
#endif
}

void loop() {
#if defined(TEST_PWM)
  testPatternLoop();
#else
  lampLoop();
#endif
}
