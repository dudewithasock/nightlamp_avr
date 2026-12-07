#pragma once
// Brightness pot signal processing (pure logic, host-testable): smoothing, hysteresis and the
// mapping from pot position to master level.

#include <stdint.h>

#include "fixed.h"

// Exponential smoothing plus "backlash" hysteresis on 12-bit ADC readings.
//
// The backlash variant moves the output only as far as needed to keep the filtered reading within
// +-POT_HYSTERESIS_COUNTS of it. Unlike a plain threshold it does not jump by a whole hysteresis
// band at a time (no visible brightness steps while turning), and it still never toggles on noise.
class PotFilter {
 public:
  // Feed one reading (0..4095). Returns true if value() changed.
  bool update(uint16_t raw);

  // Start over at this reading without smoothing (first sample after the lamp was switched on:
  // the knob may have been turned while the lamp was off).
  void reset(uint16_t raw);

  // Stable reading, 0..4095.
  uint16_t value() const { return out_; }

 private:
  uint16_t ema_ = 0;  // filtered reading with 4 extra fraction bits (0..65520)
  uint16_t out_ = 0;
};

// Pot reading (0..4095) -> master level (Q16): end dead zones, optional reversal, power curve,
// POT_MIN_LEVEL at the bottom and Q16_ONE at the top. Monotonic.
q16_t potLevelFromRaw(uint16_t raw);
