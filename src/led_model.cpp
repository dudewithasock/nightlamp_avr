#include "led_model.h"

#include "config.h"

static_assert(V_DESIGN_MV > LED_VF_RED_MV && V_DESIGN_MV > LED_VF_GREEN_MV && V_DESIGN_MV > LED_VF_BLUE_MV,
              "V_DESIGN_MV must be above every Vf, otherwise the design current is zero");

uint16_t vddCompensationScale(uint16_t vddMv, uint16_t vfMv) {
  if (vddMv <= vfMv) return VDD_COMP_MAX_Q12;
  // (V_DESIGN - Vf) < 2^12 mV, so the shifted numerator stays below 2^24: no overflow.
  const uint32_t num = static_cast<uint32_t>(V_DESIGN_MV - vfMv) << 12;
  const uint32_t den = vddMv - vfMv;
  uint32_t scale = (num + den / 2) / den;
  if (scale < VDD_COMP_MIN_Q12) scale = VDD_COMP_MIN_Q12;
  if (scale > VDD_COMP_MAX_Q12) scale = VDD_COMP_MAX_Q12;
  return static_cast<uint16_t>(scale);
}

ChannelScale vddCompensation(uint16_t vddMv) {
  return {vddCompensationScale(vddMv, LED_VF_RED_MV),
          vddCompensationScale(vddMv, LED_VF_GREEN_MV),
          vddCompensationScale(vddMv, LED_VF_BLUE_MV)};
}
