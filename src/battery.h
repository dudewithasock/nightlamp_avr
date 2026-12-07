#pragma once
// Battery voltage filter and low-battery lockout (pure logic, host-testable).
//
//   unlocked --(filtered VDD < LOW_BATT_CUTOFF_MV for LOW_BATT_CONSECUTIVE readings, no USB)--> locked
//   locked   --(filtered VDD >= LOW_BATT_RESUME_MV, or USB present)--> unlocked
//
// While locked the lamp fades out and ignores touches. USB present means the lamp runs from the
// charger, so the lockout never applies then.

#include <stdint.h>

#include "config.h"

class BatteryMonitor {
 public:
  // First reading after a wake-up: the filter restarts at this value (the voltage may have changed
  // a lot while the lamp was off, e.g. recovered or charged).
  void restart(uint16_t vddMv, bool usbPresent);

  // Periodic reading while the lamp is lit.
  void update(uint16_t vddMv, bool usbPresent);

  // Filtered VDD; V_DESIGN_MV until the first reading (neutral compensation).
  uint16_t vddMv() const { return static_cast<uint16_t>(filtered_ >> FRAC_BITS); }

  bool lockedOut() const { return locked_; }

 private:
  static constexpr uint8_t FRAC_BITS = 4;
  void evaluate(bool usbPresent);

  uint32_t filtered_ = static_cast<uint32_t>(V_DESIGN_MV) << FRAC_BITS;
  uint8_t lowCount_ = 0;
  bool locked_ = false;
};
