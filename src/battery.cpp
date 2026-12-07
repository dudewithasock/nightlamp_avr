#include "battery.h"

void BatteryMonitor::restart(uint16_t vddMv, bool usbPresent) {
  filtered_ = static_cast<uint32_t>(vddMv) << FRAC_BITS;
  evaluate(usbPresent);
}

void BatteryMonitor::update(uint16_t vddMv, bool usbPresent) {
  // Exponential filter with FRAC_BITS fraction bits. PWM switching puts some ripple on VDD; the
  // filter keeps it out of the compensation (no brightness wobble) and out of the cutoff decision.
  const int32_t target = static_cast<int32_t>(vddMv) << FRAC_BITS;
  filtered_ = static_cast<uint32_t>(static_cast<int32_t>(filtered_) +
                                    ((target - static_cast<int32_t>(filtered_)) >> VDD_FILTER_SHIFT));
  evaluate(usbPresent);
}

void BatteryMonitor::evaluate(bool usbPresent) {
  if (usbPresent) {
    lowCount_ = 0;
    locked_ = false;
    return;
  }
  const uint16_t v = vddMv();
  if (locked_) {
    if (v >= LOW_BATT_RESUME_MV) {
      locked_ = false;
      lowCount_ = 0;
    }
    return;
  }
  if (v < LOW_BATT_CUTOFF_MV) {
    if (lowCount_ < LOW_BATT_CONSECUTIVE) ++lowCount_;
    if (lowCount_ >= LOW_BATT_CONSECUTIVE) locked_ = true;
  } else {
    lowCount_ = 0;
  }
}
