#pragma once
// Rotary encoder A/B on PC0/PC1 (hardware module).
//
// Both pins have a pin-change interrupt on both edges. The ISR only runs the quadrature decoder
// and adds the result to a signed detent counter; the main loop collects the counter.
// The internal pull-ups are on only while the lamp is lit: in a detent both contacts are open, but
// if the knob ever rests between detents a closed contact would draw ~100 uA through a pull-up.

#include <stdint.h>

// Pins parked: no pull-up, input buffer off, no interrupt (lamp off).
void encoderInit();

// Lamp switched on: pull-ups on, decoder reset, interrupts on both edges of A and B.
void encoderEnable();

// Lamp switched off: interrupts and pull-ups off, input buffers disabled.
void encoderDisable();

// Detents counted since the last call (+ = "B leads A"), and reset the counter.
int8_t encoderTakeDetents();
