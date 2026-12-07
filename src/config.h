#pragma once
// All tunables of the night lamp in one place.
//
// Rules for this file:
//   - Pure C++ (no Arduino, no <avr/io.h>): the host unit tests include it too.
//   - Units are part of the names (_MS, _US, _MV, _OHM, _MA, _PCT ...).
//   - Feature switches are preprocessor macros (so whole drivers can be compiled out) and can be
//     overridden from platformio.ini with -D...; everything else is constexpr.

#include <stdint.h>

#include "fixed.h"

// =====================================================================================================
// Feature flags
// =====================================================================================================

// Encoder push switch on PA3 toggles a warm-white mode (step 12). Off: PA3 is treated as unused.
#ifndef HAS_ENCODER_PUSH
#define HAS_ENCODER_PUSH 0
#endif

// AO3401A load-sharing P-FET fitted? Without it the lamp hangs directly on the charger output, so
// the LED current must stay small while USB is present (otherwise the TC4056A never terminates).
#ifndef LOAD_SHARING_FET_FITTED
#define LOAD_SHARING_FET_FITTED 0
#endif

// =====================================================================================================
// PWM (TCA0, see pwm.h)
// =====================================================================================================

// Full-scale duty value = TCA0 TOP. 4095 -> 12-bit resolution, 10 MHz / 4096 = 2.44 kHz PWM:
// fast enough to avoid visible flicker and stroboscopic effects, fine enough for dim night levels.
constexpr uint16_t PWM_MAX = 4095;

// =====================================================================================================
// LED hardware description (from the design brief; refine after measuring the real LEDs)
// =====================================================================================================

// Number of 5050 RGB packages; every package has one die per colour, each die with its own
// series resistor, all dies of one colour in parallel on one AO3400A.
constexpr uint8_t LED_COUNT = 8;

// Series resistor per die. Starting values from the brief; tune after measuring Vf.
constexpr uint16_t LED_R_RED_OHM   = 470;
constexpr uint16_t LED_R_GREEN_OHM = 270;
constexpr uint16_t LED_R_BLUE_OHM  = 270;

// Forward voltage per die at the operating current. PLACEHOLDERS until measured (~5 mA).
constexpr uint16_t LED_VF_RED_MV   = 2200;
constexpr uint16_t LED_VF_GREEN_MV = 3000;
constexpr uint16_t LED_VF_BLUE_MV  = 3000;

// Typical luminous intensity per die at 20 mA (datasheet mid values). Only used to derive the
// starting white-balance weights; the eye has the final say.
constexpr uint16_t LED_RED_MCD   = 700;
constexpr uint16_t LED_GREEN_MCD = 1750;
constexpr uint16_t LED_BLUE_MCD  = 500;

// =====================================================================================================
// Colour pipeline (color.h): hue -> RGB -> white balance -> x level -> gamma -> x channel scale
// =====================================================================================================

// Exponent of the level -> PWM duty curve. Levels are "perceptual": with ~2.2, equal level steps
// look like equal brightness steps, and the dim end gets most of the PWM resolution.
constexpr double GAMMA = 2.2;

// White balance as LINEAR-LIGHT factors per channel (1.0 = the channel may reach full duty).
// Starting point: scale every die down to the luminous intensity of the dimmest one (blue), so all
// primaries of the colour wheel are equally bright and yellow/cyan do not lean towards green
// (red 500/700 = 0.71, green 500/1750 = 0.29, blue 1.0). Tune by eye: lower a factor if that colour
// dominates mixed hues. color.cpp converts these to the pre-gamma domain (w^(1/GAMMA)).
constexpr double LED_MIN_MCD = cx::min3(LED_RED_MCD, LED_GREEN_MCD, LED_BLUE_MCD);
constexpr double WB_RED_LINEAR   = LED_MIN_MCD / LED_RED_MCD;
constexpr double WB_GREEN_LINEAR = LED_MIN_MCD / LED_GREEN_MCD;
constexpr double WB_BLUE_LINEAR  = LED_MIN_MCD / LED_BLUE_MCD;

// Hue used until one has been stored (0..65535 = full circle; 5461 = 30 deg = warm orange).
constexpr uint16_t DEFAULT_HUE = 5461;

// =====================================================================================================
// Touch input (AT42QT1010) and on/off/stage behaviour (ui_state.h)
// =====================================================================================================

// QT1010 OUT level while a finger is on the pad. The chip drives OUT push-pull, active high.
constexpr bool TOUCH_ACTIVE_HIGH = true;

// A second touch edge within this time of the last accepted one is treated as a re-trigger
// (e.g. a finger sliding on the pad) and ignored.
constexpr uint16_t TOUCH_RETRIGGER_MS = 50;

// A touch less than this after the previous touch steps to the next stage; a touch after a longer
// pause switches the lamp off. Exactly STAGE_WINDOW_MS counts as "pause".
constexpr uint16_t STAGE_WINDOW_MS = 1000;

// Brightness stages, as perceptual levels (before gamma). Touch on -> stage 1; quick touches step
// 1 -> 2 -> 3 -> 1 ...
constexpr uint8_t STAGE_COUNT = 3;
constexpr q16_t STAGE_LEVELS[STAGE_COUNT] = {
    q16FromPercent(8),
    q16FromPercent(35),
    q16FromPercent(100),
};
