#include "vdd.h"

#include <Arduino.h>

#include "adc.h"
#include "config.h"

namespace {

// sum of 2^ADC_SAMPLES_LOG2 conversions -> mV:
//   mV = sum / 2^n / 4096 x 1024 mV x 10 = sum x 10240 / 2^(12 + n)
constexpr uint32_t VDD_REF_X10_MV = 10240;
constexpr uint8_t VDD_SUM_SHIFT = 12 + ADC_SAMPLES_LOG2;

}  // namespace

uint16_t vddMeasureMv() {
  adcPowerUp(AdcRef::Int1V024);
  // The first reading after switching to the internal reference is thrown away: it can still
  // contain the reference's start-up transient.
  (void)adcRead(ADC_MUXPOS_VDDDIV10_gc);
  const uint32_t sum = adcRead(ADC_MUXPOS_VDDDIV10_gc);
  adcPowerDown();

  const uint32_t mv = (sum * VDD_REF_X10_MV + (1UL << (VDD_SUM_SHIFT - 1))) >> VDD_SUM_SHIFT;
  return static_cast<uint16_t>((mv * VDD_CAL_PERMILLE + 500) / 1000);
}
