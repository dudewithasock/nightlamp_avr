#pragma once
// All tunables of the night lamp in one place.
//
// Rules for this file:
//   - Pure C++ (no Arduino, no <avr/io.h>): the host unit tests include it too.
//   - Units are part of the names (_MS, _US, _MV, _OHM, _MA, _PCT ...).
//   - Feature switches are preprocessor macros (so whole drivers can be compiled out) and can be
//     overridden from platformio.ini with -D...; everything else is constexpr.

#include <stdint.h>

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
