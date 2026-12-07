#pragma once
// Electrical model of the LED channels (pure logic, host-testable).
//
// Per die: I = (VDD - Vf) / R while the MOSFET is on. All dies of a colour are in parallel, each with
// its own resistor, so a channel draws LED_COUNT x that, times the PWM duty.

#include <stdint.h>

#include "color.h"

// Q12 multiplier (V_DESIGN - Vf) / (VDD - Vf) for one channel, clamped to
// [VDD_COMP_MIN_Q12, VDD_COMP_MAX_Q12]. VDD <= Vf gives the maximum.
uint16_t vddCompensationScale(uint16_t vddMv, uint16_t vfMv);

// The three channel multipliers for the colour pipeline's ChannelScale hook.
ChannelScale vddCompensation(uint16_t vddMv);

// Estimated total LED current in microamps for the given PWM duties at VDD:
//   sum over channels of LED_COUNT x duty / PWM_MAX x (VDD - Vf) / R
uint32_t estimateLedCurrentUa(const Rgb12& duty, uint16_t vddMv);

// Common Q12 factor for all three channels that brings the estimated current down to limitMa
// (SCALE_ONE if it is already below). One factor for all channels keeps the colour unchanged.
uint16_t currentLimitScale(const Rgb12& duty, uint16_t vddMv, uint16_t limitMa);

// Applies the same Q12 factor to all three duties.
Rgb12 scaleAll(const Rgb12& duty, uint16_t scaleQ12);

// USB current limit with a smooth transition: the limit is blended in over USB_LIMIT_RAMP_MS when
// USB appears and blended out again when it goes away.
class UsbCurrentLimiter {
 public:
  // Jump straight to the state for `usbPresent` (lamp switched on: no ramp from a stale state, in
  // particular no 300 ms of unlimited current when USB is already plugged in).
  void reset(bool usbPresent, uint32_t nowMs);

  // Duties after VDD compensation -> duties to output.
  Rgb12 apply(const Rgb12& duty, uint16_t vddMv, bool usbPresent, uint32_t nowMs);

 private:
  void advance(bool usbPresent, uint32_t nowMs);

  q16_t blend_ = 0;  // 0 = no limit, Q16_ONE = full limit
  uint32_t lastMs_ = 0;
};
