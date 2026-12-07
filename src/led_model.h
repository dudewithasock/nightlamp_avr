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
