#pragma once
// Sunset fade maths (pure logic, host-testable).
//
// A fade runs a factor linearly from a start value down to exactly 0 over a duration. The factor
// multiplies the perceptual (pre-gamma) level, so "linear" here means linear in perceived
// brightness: the light seems to dim at a steady pace instead of dropping fast at first and then
// crawling. The same class also drives the short low-battery shutdown fade.

#include <stdint.h>

#include "fixed.h"

class Fade {
 public:
  // Start (or restart) a fade at nowMs from `from` down to 0 over durationMs.
  // To restart a running fade without a visible jump, pass its current factor as `from`.
  void start(uint32_t nowMs, q16_t from, uint32_t durationMs);

  void cancel() { active_ = false; }
  bool active() const { return active_; }

  // Current factor: Q16_ONE if no fade is active, `from` at the start, 0 from the end on.
  q16_t factor(uint32_t nowMs) const;

  // True once an active fade has reached 0 (the lamp should switch off).
  bool finished(uint32_t nowMs) const;

 private:
  uint32_t startMs_ = 0;
  uint32_t durationMs_ = 0;
  uint16_t scaledDuration_ = 0;  // durationMs_ >> shift_, fits 16 bits
  uint8_t shift_ = 0;
  q16_t from_ = Q16_ONE;
  bool active_ = false;
};

// Moves `hue` towards red (hue 0) along the shorter way round the colour wheel, by up to
// `maxShift`, scaled with how far the fade has progressed (1 - factor). Never overshoots red.
uint16_t shiftHueTowardsRed(uint16_t hue, uint16_t maxShift, q16_t fadeFactor);
