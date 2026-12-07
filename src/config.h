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

// Visibility floor of the lit lamp. The final level is
//     LEVEL_FLOOR + (1 - LEVEL_FLOOR) x stage x pot      (then x sunset factor)
// so no stage/pot combination can end up dark: with 12-bit PWM and gamma 2.2, stage 8 % x pot 3 %
// = 0.24 % would be 0.007 PWM counts, i.e. off. The floor is derived so that the dimmest channel
// after white balance still gets LEVEL_FLOOR_PWM_COUNTS at full hue intensity. Raise the counts if the
// dimmest setting is too dark, lower them if it is too bright. The sunset fade still goes to 0.
constexpr double LEVEL_FLOOR_PWM_COUNTS = 2.0;
constexpr q16_t LEVEL_FLOOR = q16FromRatio(
    cx::pow(LEVEL_FLOOR_PWM_COUNTS / PWM_MAX, 1.0 / GAMMA) /
    cx::pow(cx::min3(WB_RED_LINEAR, WB_GREEN_LINEAR, WB_BLUE_LINEAR), 1.0 / GAMMA));

// =====================================================================================================
// Brightness pot (pot.h, pot_curve.h)
// =====================================================================================================

// Sampling while the lamp is lit. Each sample: PA7 high, wait for the wiper to settle, 16 ADC
// conversions against VDD (ratiometric: independent of the battery voltage), PA7 low again.
constexpr uint16_t POT_SAMPLE_INTERVAL_MS = 50;
constexpr uint16_t POT_SETTLE_US = 500;  // longer if the wiper has a filter capacitor

// Smoothing: exponential filter, each new sample has weight 1 / 2^POT_FILTER_SHIFT.
constexpr uint8_t POT_FILTER_SHIFT = 2;

// Hysteresis ("backlash") in ADC counts: the output only follows once the filtered reading has
// moved more than this away from it, so reading noise never makes the light flicker. 41 = 1 %.
constexpr uint16_t POT_HYSTERESIS_COUNTS = 41;

// Ignored travel at each end of the pot (ADC counts), so both ends are reliably reachable
// despite the hysteresis and the pot's own end resistance.
constexpr uint16_t POT_END_DEADZONE_COUNTS = 60;

// Mapping of the pot position x (0..1) to the master level:
//     POT_MIN_LEVEL + (1 - POT_MIN_LEVEL) x x^POT_CURVE_EXPONENT
// An exponent > 1 gives more resolution at the dim end (log-like); 1.0 is linear.
constexpr q16_t POT_MIN_LEVEL = q16FromPercent(3);
constexpr double POT_CURVE_EXPONENT = 2.0;

// Set if turning the knob clockwise makes the lamp darker.
constexpr bool POT_REVERSED = false;

// =====================================================================================================
// Rotary encoder -> hue (encoder.h, quadrature.h, hue_control.h)
// =====================================================================================================

// Hue change per detent: 2048 = 8/256 of the colour wheel -> 32 detents per full colour turn.
constexpr uint16_t HUE_STEP_PER_DETENT = 2048;

// Acceleration: a detent that follows the previous one within ENC_ACCEL_MS moves the hue
// ENC_ACCEL_FACTOR steps, within ENC_ACCEL_FAST_MS ENC_ACCEL_FAST_FACTOR steps.
constexpr uint16_t ENC_ACCEL_MS = 50;
constexpr uint8_t ENC_ACCEL_FACTOR = 2;
constexpr uint16_t ENC_ACCEL_FAST_MS = 25;
constexpr uint8_t ENC_ACCEL_FAST_FACTOR = 4;

// Set if turning clockwise moves the hue backwards (red -> magenta -> blue ...).
constexpr bool ENCODER_REVERSED = false;

// Time for the internal pull-ups (~20-50 kohm) to charge the encoder lines after enabling them.
constexpr uint16_t ENC_PULLUP_SETTLE_US = 20;

// Warm-white mode (only with HAS_ENCODER_PUSH): the colour shown instead of the hue, as colour
// components before white balance (0..65535, same perceptual scale as the colour wheel). Default:
// roughly 2700 K (sRGB 255/169/87). It goes through the same white balance, level, gamma and
// compensation as every hue, so tune the white balance first, then this.
constexpr uint16_t WARM_WHITE_R = 65535;
constexpr uint16_t WARM_WHITE_G = 43400;
constexpr uint16_t WARM_WHITE_B = 22300;

// =====================================================================================================
// Sunset fade (sunset.h, buttons.h, dip.h)
// =====================================================================================================

// Software debounce of the push buttons: a press counts after this long without further bounce.
constexpr uint16_t BUTTON_DEBOUNCE_MS = 20;

// Fade duration selected by the two DIP switches, read when the fade starts.
// Index: bit 0 = DIP 1 ON, bit 1 = DIP 2 ON ("ON" = contact closed = pin reads low).
//   both OFF -> [0], DIP 1 ON -> [1], DIP 2 ON -> [2], both ON -> [3]
// -DTEST_SUNSET_SHORT (env:test_sunset) turns the minutes into seconds for bench tests.
#if defined(TEST_SUNSET_SHORT)
constexpr uint32_t SUNSET_TIME_UNIT_MS = 1000UL;        // seconds
#else
constexpr uint32_t SUNSET_TIME_UNIT_MS = 60UL * 1000UL;  // minutes
#endif
constexpr uint32_t SUNSET_DURATION_MS[4] = {
    5 * SUNSET_TIME_UNIT_MS,
    15 * SUNSET_TIME_UNIT_MS,
    30 * SUNSET_TIME_UNIT_MS,
    60 * SUNSET_TIME_UNIT_MS,
};

// Optional: let the hue drift towards red while the sunset fades (by up to SUNSET_RED_SHIFT_MAX at
// the very end; 5461 = 30 degrees). Off by default.
#ifndef SUNSET_RED_SHIFT
#define SUNSET_RED_SHIFT 0
#endif
constexpr uint16_t SUNSET_RED_SHIFT_MAX = 5461;

// Time for the internal pull-ups to charge the DIP switch lines before they are read.
constexpr uint16_t DIP_SETTLE_US = 10;

// =====================================================================================================
// VDD measurement, LED compensation, low battery (vdd.h, led_model.h, battery.h)
// =====================================================================================================

// VDD is measured once right after the lamp is switched on, then every VDD_MEASURE_INTERVAL_MS.
constexpr uint16_t VDD_MEASURE_INTERVAL_MS = 1000;

// Gain trim of the VDD measurement in permille (internal 1.024 V reference: a few % tolerance).
// Measure VDD with a good meter: VDD_CAL_PERMILLE = 1000 x meter / (value reported by the lamp).
constexpr uint16_t VDD_CAL_PERMILLE = 1000;

// Smoothing of the VDD readings: each new reading has weight 1 / 2^VDD_FILTER_SHIFT.
constexpr uint8_t VDD_FILTER_SHIFT = 2;

// LED current compensation. The current of a die is (VDD - Vf) / R, so at a higher battery voltage
// the LEDs get brighter and the colour shifts (red has a much lower Vf than green/blue). Each channel
// is scaled by (V_DESIGN - Vf) / (VDD - Vf), i.e. the lamp always looks as it does at V_DESIGN_MV.
// The scale is clamped to [VDD_COMP_MIN, VDD_COMP_MAX] (Q12, 4096 = x1.0), because the simple
// model falls apart near VDD = Vf and a wrong Vf must not drive a channel to extremes.
constexpr uint16_t V_DESIGN_MV = 3400;
constexpr uint16_t VDD_COMP_MIN_Q12 = 1024;  // x0.25
constexpr uint16_t VDD_COMP_MAX_Q12 = 8192;  // x2.0

// Low-battery cutoff: when the filtered VDD stays below LOW_BATT_CUTOFF_MV for
// LOW_BATT_CONSECUTIVE measurements in a row (= seconds), the lamp fades out over LOW_BATT_FADE_MS
// and ignores touches until VDD has recovered to LOW_BATT_RESUME_MV (or USB is plugged in).
// The hysteresis keeps a battery that recovers a little after the load is gone from switching on
// again and again. 3.3 V stays well above the DW01 protection's cutoff (~2.4-2.9 V).
constexpr uint16_t LOW_BATT_CUTOFF_MV = 3300;
constexpr uint16_t LOW_BATT_RESUME_MV = 3500;
constexpr uint8_t LOW_BATT_CONSECUTIVE = 5;
constexpr uint16_t LOW_BATT_FADE_MS = 2000;
static_assert(LOW_BATT_RESUME_MV > LOW_BATT_CUTOFF_MV, "low-battery hysteresis must be positive");

// Feedback for an ignored touch while locked out: a short, dim red blink.
#ifndef LOW_BATT_BLINK
#define LOW_BATT_BLINK 1
#endif
constexpr uint16_t LOW_BATT_BLINK_MS = 150;
constexpr q16_t LOW_BATT_BLINK_LEVEL = q16FromPercent(20);

// =====================================================================================================
// USB detect and LED current limit (usb.h, led_model.h)
// =====================================================================================================

// PB3 is polled every USB_POLL_INTERVAL_MS while the lamp is lit; a new state is accepted after
// USB_DEBOUNCE_POLLS equal readings in a row (contact bounce of the USB-C plug).
constexpr uint16_t USB_POLL_INTERVAL_MS = 100;
constexpr uint8_t USB_DEBOUNCE_POLLS = 3;

// While USB is present, the estimated total LED current (model: LED_COUNT, LED_R_*_OHM,
// LED_VF_*_MV, see led_model.h) is capped. Without the load-sharing FET the lamp hangs on the
// TC4056A's output, and the charger only terminates when its output current falls below its
// termination current (C/10 of the programmed charge current), so the LED load must stay well below
// that. With the FET fitted the lamp runs from USB (VDD up to ~4.7 V via the Schottky; the VDD
// compensation and the current model both use the measured VDD) and may draw more.
#if LOAD_SHARING_FET_FITTED
constexpr uint16_t USB_LED_LIMIT_MA = 300;
#else
constexpr uint16_t USB_LED_LIMIT_MA = 50;
#endif

// The limit fades in/out over this time when USB is plugged in or removed (no visible jump).
constexpr uint16_t USB_LIMIT_RAMP_MS = 300;

// =====================================================================================================
// Persistent settings in EEPROM (storage.h, storage_logic.h)
// =====================================================================================================

// The hue is saved once the encoder has been idle this long (lamp on), and when the lamp goes off
// with an unsaved change. Rare writes + a 16-slot ring: ~1.6 million saves before the EEPROM's
// 100k-cycle endurance is reached.
constexpr uint16_t STORE_DELAY_MS = 4000;

// Ring of slots spreading the wear; each slot is 8 bytes and lies inside one 32-byte EEPROM page.
constexpr uint8_t STORAGE_SLOT_COUNT = 16;
constexpr uint8_t STORAGE_EEPROM_OFFSET = 0;  // byte offset of the ring in the 256-byte EEPROM

// =====================================================================================================
// ADC (adc.h)
// =====================================================================================================

// Conversions accumulated per reading (log2). 4 -> 16 x 12-bit = at most 65520, fits uint16_t.
constexpr uint8_t ADC_SAMPLES_LOG2 = 4;

// Sample duration in ADC clock cycles (CLK_ADC = 2.5 MHz -> 6.4 us). Long enough for the pot
// wiper's source impedance and the internal VDD/10 divider.
constexpr uint8_t ADC_SAMPLE_DURATION_CLKS = 16;

// =====================================================================================================
// Sanity checks of the values above (the firmware relies on these; a bad edit fails the build)
// =====================================================================================================

static_assert(STAGE_COUNT >= 1, "need at least one stage");
static_assert(STAGE_COUNT < 2 || STAGE_LEVELS[0] < STAGE_LEVELS[1], "stage levels must increase");
static_assert(STAGE_COUNT < 3 || STAGE_LEVELS[1] < STAGE_LEVELS[2], "stage levels must increase");
static_assert(STAGE_LEVELS[0] > 0, "stage 1 must not be dark");
static_assert(LEVEL_FLOOR > 0 && LEVEL_FLOOR < q16FromPercent(25),
              "LEVEL_FLOOR out of range: check LEVEL_FLOOR_PWM_COUNTS and the white balance");
static_assert(POT_MIN_LEVEL < Q16_ONE, "the pot needs some range");
static_assert(POT_CURVE_EXPONENT > 0.0, "pot curve exponent must be positive");
static_assert(ENC_ACCEL_FAST_MS < ENC_ACCEL_MS, "fast acceleration threshold must be the shorter one");
static_assert(ENC_ACCEL_FACTOR >= 1 && ENC_ACCEL_FAST_FACTOR >= ENC_ACCEL_FACTOR, "acceleration factors");
static_assert(SUNSET_DURATION_MS[0] > 0, "sunset durations must be positive");
static_assert(SUNSET_DURATION_MS[3] < 70UL * 60UL * 1000UL, "sunset duration above ~70 min: check sunset.cpp scaling");
static_assert(VDD_COMP_MIN_Q12 <= 4096 && VDD_COMP_MAX_Q12 >= 4096, "compensation range must include x1.0");
static_assert(LOW_BATT_CUTOFF_MV > LED_VF_GREEN_MV && LOW_BATT_CUTOFF_MV > LED_VF_BLUE_MV &&
                  LOW_BATT_CUTOFF_MV > LED_VF_RED_MV,
              "the lamp would still be lit below the LEDs' forward voltage");
static_assert(USB_LED_LIMIT_MA > 0, "USB current limit must allow some light");
static_assert(STORE_DELAY_MS > ENC_ACCEL_MS, "save delay shorter than a pause between detents");
