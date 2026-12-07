#pragma once
// Supply voltage measurement (hardware module).
//
// The MCU runs straight from the battery, so VDD is the battery voltage. ADC0 measures the internal
// VDD/10 divider (MUXPOS = VDDDIV10) against the internal 1.024 V reference:
//   VDD = RESULT / 4096 x 1.024 V x 10, with 16 accumulated conversions -> mV = sum x 5 / 32.
// Range up to 10.2 V, resolution 2.5 mV per conversion. The ADC and the reference are powered only
// during the measurement (~0.4 ms).

#include <stdint.h>

// One VDD measurement in millivolts (uncalibrated value x VDD_CAL_PERMILLE / 1000).
uint16_t vddMeasureMv();
