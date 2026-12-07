#pragma once
// 12-bit PWM for the three LED channels on TCA0 (hardware module).
//
// TCA0 runs in normal (16-bit, not split) mode, single-slope PWM, clocked from CLK_PER (10 MHz)
// without prescaler, PER = PWM_MAX = 4095 -> 4096 counts per period -> ~2.44 kHz, 12-bit resolution.
// Compare channels 0/1/2 drive WO0/WO1/WO2 = PB0/PB1/PB2 = red/green/blue MOSFET gates.
//
// Duty values are 0..PWM_MAX:
//   0        -> compare output disabled, the pin is a plain low output: guaranteed no pulse at all
//   PWM_MAX  -> compare value above TOP, the output never gets cleared: 100 % on
//   between  -> duty = value / 4096

#include <stdint.h>

// Take TCA0 over from megaTinyCore (which set it up in split mode for analogWrite) and configure it
// for 12-bit single-slope PWM. The timer is left stopped with all outputs low; call pwmEnable().
void pwmInit();

// Start the timer. Channels light up with the duties given to pwmSet() (before or after this
// call) from the next PWM period on; after pwmOff() all duties are 0 until the next pwmSet().
void pwmEnable();

// Stop the timer, forget the duties and drive all three gates low. Use before power-down: a stopped
// timer would otherwise freeze an output in whatever state it had (possibly high = LED on while
// asleep).
void pwmOff();

// Set the three duties (0..PWM_MAX, larger values are clamped). The new values take effect
// together at the start of the next PWM period, so a change never produces a runt or double pulse.
void pwmSet(uint16_t r, uint16_t g, uint16_t b);
