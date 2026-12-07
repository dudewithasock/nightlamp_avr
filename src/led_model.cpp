#include "led_model.h"

#include "config.h"

static_assert(USB_LED_LIMIT_MA < 500, "limit arithmetic assumes less than 500 mA");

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

namespace {

// Current of one channel at full duty, in microamps: LED_COUNT x (VDD - Vf) [mV] / R [ohm] x 1000.
// Worst case 10 LEDs x 2.7 V / 100 ohm = 270 mA = 270000 uA: fits 32 bits with room to spare.
uint32_t channelFullScaleUa(uint16_t vddMv, uint16_t vfMv, uint16_t rOhm) {
  if (vddMv <= vfMv) return 0;
  return static_cast<uint32_t>(LED_COUNT) * (vddMv - vfMv) * 1000UL / rOhm;
}

// fullScale x duty / PWM_MAX; fullScale < 2^19 and duty < 2^12, so the product fits 32 bits.
uint32_t channelUa(uint32_t fullScaleUa, uint16_t duty) {
  return fullScaleUa * duty / PWM_MAX;
}

}  // namespace

uint32_t estimateLedCurrentUa(const Rgb12& duty, uint16_t vddMv) {
  return channelUa(channelFullScaleUa(vddMv, LED_VF_RED_MV, LED_R_RED_OHM), duty.r) +
         channelUa(channelFullScaleUa(vddMv, LED_VF_GREEN_MV, LED_R_GREEN_OHM), duty.g) +
         channelUa(channelFullScaleUa(vddMv, LED_VF_BLUE_MV, LED_R_BLUE_OHM), duty.b);
}

uint16_t currentLimitScale(const Rgb12& duty, uint16_t vddMv, uint16_t limitMa) {
  const uint32_t currentUa = estimateLedCurrentUa(duty, vddMv);
  const uint32_t limitUa = static_cast<uint32_t>(limitMa) * 1000UL;
  if (currentUa <= limitUa) return SCALE_ONE;
  // limitUa < 2^19 (500 mA), x 4096 < 2^31: no overflow. Rounded down: stay below the limit.
  return static_cast<uint16_t>((limitUa << 12) / currentUa);
}

Rgb12 scaleAll(const Rgb12& duty, uint16_t scaleQ12) {
  return {scaleDuty(duty.r, scaleQ12), scaleDuty(duty.g, scaleQ12), scaleDuty(duty.b, scaleQ12)};
}

void UsbCurrentLimiter::reset(bool usbPresent, uint32_t nowMs) {
  blend_ = usbPresent ? Q16_ONE : 0;
  lastMs_ = nowMs;
}

void UsbCurrentLimiter::advance(bool usbPresent, uint32_t nowMs) {
  const uint32_t elapsed = nowMs - lastMs_;
  lastMs_ = nowMs;
  // Linear ramp: a full 0 -> 1 transition takes USB_LIMIT_RAMP_MS. The step is rounded up, so with
  // frequent small steps the ramp still completes within that time instead of a little after it.
  const uint32_t step = elapsed >= USB_LIMIT_RAMP_MS
                            ? Q16_ONE
                            : (elapsed * Q16_ONE + USB_LIMIT_RAMP_MS - 1) / USB_LIMIT_RAMP_MS;
  if (usbPresent) {
    blend_ = (Q16_ONE - blend_ <= step) ? Q16_ONE : static_cast<q16_t>(blend_ + step);
  } else {
    blend_ = (blend_ <= step) ? 0 : static_cast<q16_t>(blend_ - step);
  }
}

Rgb12 UsbCurrentLimiter::apply(const Rgb12& duty, uint16_t vddMv, bool usbPresent, uint32_t nowMs) {
  advance(usbPresent, nowMs);
  if (blend_ == 0) return duty;
  const uint16_t limit = currentLimitScale(duty, vddMv, USB_LED_LIMIT_MA);
  if (limit == SCALE_ONE) return duty;
  // Blend between "no limit" (SCALE_ONE) and the full limit factor.
  const uint16_t reduction = static_cast<uint16_t>((static_cast<uint32_t>(SCALE_ONE - limit) * blend_) >> 16);
  return scaleAll(duty, SCALE_ONE - reduction);
}
