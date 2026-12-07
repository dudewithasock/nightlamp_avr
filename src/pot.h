#pragma once
// Brightness pot driver (hardware module).
//
// Wiring: PA7 (output) -> pot top, pot bottom -> GND, wiper -> PA4 (ADC AIN4). PA7 is high only
// while a sample is taken, so the pot draws no current between readings or while the lamp is off.
//
// Sampling is split over two main-loop passes so the settle time is not a busy wait:
//   pass 1: PA7 high, remember the time       pass 2 (>= POT_SETTLE_US later): sample, PA7 low

#include <stdint.h>

#include "fixed.h"

// PA7 as output, low (pot unpowered); PA4 stays an analog input with the digital buffer disabled.
void potInit();

// The lamp was switched on: take one complete reading right away (blocks ~0.7 ms), so the very
// first frame already has the current knob position.
void potEnable();

// The lamp was switched off: unpower the pot and abort a sample in progress.
void potDisable();

// Call on every main-loop pass while lit. Returns true when potLevel() changed.
bool potService(uint32_t nowMs);

// Current master level (Q16) derived from the pot.
q16_t potLevel();
