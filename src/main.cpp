// Night lamp firmware - entry point.
//
// megaTinyCore's main() runs init() (clock, ADC, TCA0 split mode, millis on TCB1), then setup()
// once and loop() forever. setup() first undoes what we do not want from init().

#include <Arduino.h>

#include "battery.h"
#include "buttons.h"
#include "color.h"
#include "config.h"
#include "debug.h"
#include "dip.h"
#include "encoder.h"
#include "hue_control.h"
#include "led_model.h"
#include "pot.h"
#include "power.h"
#include "pwm.h"
#include "storage.h"
#include "sunset.h"
#include "touch.h"
#include "ui_state.h"
#include "usb.h"
#include "vdd.h"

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
ColorMode g_mode;  // warm-white mode (HAS_ENCODER_PUSH)
SavePolicy g_savePolicy;
BatteryMonitor g_battery;

// One fade engine for both reasons to fade out. A touch ends either fade at once.
Fade g_fade;
bool g_fadeIsShutdown = false;  // true: low-battery shutdown (sunset button ignored)

ChannelScale g_vddScale;  // per-channel VDD compensation, updated with every VDD reading
uint32_t g_lastVddMs = 0;

bool g_refusalBlink = false;  // dim red blink: touch ignored because of the low-battery lockout
uint32_t g_refusalBlinkStartMs = 0;

UsbCurrentLimiter g_usbLimiter;

// Lit: the debounced, polled state. Off: the pin is not monitored in standby, so read it once.
bool usbConnected() {
  return g_ui.isOn() ? usbPresent() : usbReadNow();
}

void saveSettings() {
  storageSave(Settings{g_hue.hue(), static_cast<uint8_t>(g_mode.warmWhite() ? SETTINGS_FLAG_WARM_WHITE : 0)});
  g_savePolicy.saved();
}

// fresh = first reading after a wake-up: restart the filter instead of averaging with the past.
void measureVdd(uint32_t now, bool fresh) {
  const uint16_t mv = vddMeasureMv();
  if (fresh) {
    g_battery.restart(mv, usbConnected());
  } else {
    g_battery.update(mv, usbConnected());
  }
  g_vddScale = vddCompensation(g_battery.vddMv());
  g_lastVddMs = now;
}

// Restore everything the lit lamp needs (after a wake from power-down, everything is in its
// standby state, see power.cpp).
void onLampOn(uint32_t now) {
  potEnable();  // read the knob before the first frame
  g_ui.setMasterLevel(potLevel());
  usbEnable();
  g_usbLimiter.reset(usbPresent(), now);  // limited from the first frame if USB is plugged in
  measureVdd(now, true);
  encoderEnable();
  buttonsLitEnable();
  g_hue.resetAcceleration();
  pwmEnable();
  DEBUG_LOG("on, hue %u, vdd %u mV, usb %u\n", g_hue.hue(), g_battery.vddMv(), usbPresent());
}

// The hardware side of "off" is done by powerStandby() in the same loop pass.
void onLampOff() {
  pwmOff();  // dark right now, not only once the loop reaches the standby code
  g_fade.cancel();  // UiState drops its fade factor and touch rule by itself
  g_fadeIsShutdown = false;
  if (g_savePolicy.flushNeeded()) saveSettings();  // also covers the end of a sunset fade
  DEBUG_LOG("off\n");
}

void onUiEvent(UiEvent ev, uint32_t now) {
  switch (ev) {
    case UiEvent::TurnedOn:
      onLampOn(now);
      break;
    case UiEvent::TurnedOff:
      onLampOff();
      break;
    case UiEvent::NextStage:
    case UiEvent::None:
      break;
  }
}

// A touch while the lamp is off and the battery lockout is active: re-measure (the battery may have
// recovered, or USB may be plugged in now). Returns true if the touch may switch the lamp on.
bool lockoutAllowsTouch(uint32_t now) {
  if (!g_battery.lockedOut()) return true;
  measureVdd(now, true);
  if (!g_battery.lockedOut()) return true;
  DEBUG_LOG("touch ignored, vdd %u mV\n", g_battery.vddMv());
#if LOW_BATT_BLINK
  g_refusalBlink = true;
  g_refusalBlinkStartMs = now;
  pwmEnable();
#endif
  return false;
}

void handleTouch(uint32_t now) {
  if (!g_ui.isOn() && !lockoutAllowsTouch(now)) return;
  g_refusalBlink = false;
  onUiEvent(g_ui.touch(now), now);
}

// Sunset button: fade from the current brightness to off over the DIP-selected duration.
// Pressed again during the fade: start over from the current brightness (no jump).
void startSunset(uint32_t now) {
  const uint8_t dip = dipRead();
  g_fade.start(now, g_fade.factor(now), SUNSET_DURATION_MS[dip]);
  g_ui.setTouchTurnsOff(true);  // a touch now ends the fade and switches off at once
  DEBUG_LOG("sunset, dip %u\n", dip);
}

// Battery below the cutoff for long enough: a short fade to off instead of a hard cut, then the
// lockout keeps the lamp off.
void startShutdownFade(uint32_t now) {
  g_fade.start(now, g_fade.factor(now), LOW_BATT_FADE_MS);
  g_fadeIsShutdown = true;
  g_ui.setTouchTurnsOff(true);
  DEBUG_LOG("low battery, vdd %u mV\n", g_battery.vddMv());
}

void serviceFade(uint32_t now) {
  if (!g_fade.active()) return;
  if (g_fade.finished(now)) {
    onUiEvent(g_ui.turnOff(), now);
    return;
  }
  g_ui.setFadeFactor(g_fade.factor(now));
}

// The colour to show before white balance: the warm-white constants or the (possibly
// sunset-shifted) hue.
Rgb16 displayColor(uint32_t now) {
  if (g_mode.warmWhite()) return {WARM_WHITE_R, WARM_WHITE_G, WARM_WHITE_B};
  uint16_t hue = g_hue.hue();
#if SUNSET_RED_SHIFT
  if (g_fade.active() && !g_fadeIsShutdown) {
    hue = shiftHueTowardsRed(hue, SUNSET_RED_SHIFT_MAX, g_fade.factor(now));
  }
#else
  (void)now;
#endif
  return hueToRgb(hue);
}

void updateOutput(uint32_t now) {
  const Rgb12 compensated = renderColor(displayColor(now), g_ui.level(), g_vddScale);
  const Rgb12 c = g_usbLimiter.apply(compensated, g_battery.vddMv(), usbPresent(), now);
  pwmSet(c.r, c.g, c.b);
}

// Encoder turns (and, with HAS_ENCODER_PUSH, its push switch) change the colour.
void serviceColorInput(uint32_t now) {
  const int8_t detents = encoderTakeDetents();
  if (g_mode.consumeDetents(detents)) {
    g_savePolicy.noteChange(now);  // left warm-white mode
  } else if (g_hue.apply(detents, now)) {
    g_savePolicy.noteChange(now);
  }
  if (encoderPushTakePress(now)) {
    g_mode.togglePressed();
    g_savePolicy.noteChange(now);
  }
}

// USB plugged in or pulled out while lit. Plugged in also lifts the low-battery lockout, so a
// running shutdown fade is called off.
void onUsbChange(uint32_t now) {
  DEBUG_LOG("usb %u\n", usbPresent());
  measureVdd(now, false);  // re-evaluates the lockout with the new USB state
  if (g_fadeIsShutdown && !g_battery.lockedOut()) {
    g_fade.cancel();
    g_fadeIsShutdown = false;
    g_ui.setFadeFactor(Q16_ONE);
    g_ui.setTouchTurnsOff(false);
  }
}

// Lamp off. Returns true while the refusal blink is still showing (stay awake for it).
bool serviceRefusalBlink(uint32_t now) {
  if (!g_refusalBlink) return false;
  if (now - g_refusalBlinkStartMs >= LOW_BATT_BLINK_MS) {
    g_refusalBlink = false;
    return false;
  }
  const Rgb12 c = computeChannels(0 /* red */, LOW_BATT_BLINK_LEVEL);
  pwmSet(c.r, c.g, c.b);
  return true;
}

void lampLoop() {
  const uint32_t now = millis();
  if (touchTakeEvent(now)) handleTouch(now);

  if (!g_ui.isOn()) {
    buttonsDiscardEvents();  // the sunset button has no function while the lamp is off
    if (serviceRefusalBlink(now)) {
      powerIdle();
      return;
    }
    powerStandby();  // power-down until touch or button; returns after the wake-up
    return;
  }

  if (sunsetButtonTakePress(now) && !g_fadeIsShutdown) startSunset(now);
  if (usbService(now)) onUsbChange(now);
  if (now - g_lastVddMs >= VDD_MEASURE_INTERVAL_MS) measureVdd(now, false);
  if (g_battery.lockedOut() && !g_fadeIsShutdown) startShutdownFade(now);
  serviceFade(now);
  if (!g_ui.isOn()) return;  // a fade has just ended: standby on the next pass

  // Pot and encoder keep working during a fade: the fade factor multiplies their result.
  if (potService(now)) g_ui.setMasterLevel(potLevel());
  serviceColorInput(now);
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
  // Only honour a stored warm-white flag if this build has the push switch: a build without it
  // must not start in a mode the user cannot select (e.g. after re-flashing with the flag off).
  g_mode.setWarmWhite(HAS_ENCODER_PUSH && (settings.flags & SETTINGS_FLAG_WARM_WHITE));

  touchInit();
  buttonsInit();
  dipInit();
  potInit();
  encoderInit();
  usbInit();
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
