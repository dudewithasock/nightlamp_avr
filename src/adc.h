#pragma once
// Thin ADC0 driver shared by the pot and the VDD measurement (hardware module).
//
// The ADC is only powered for the few hundred microseconds of a reading: adcPowerUp(), one or more
// adcRead(), adcPowerDown(). Main-loop use only (not re-entrant, never from an ISR).

#include <stdint.h>

enum class AdcRef : uint8_t {
  Vdd,     // ratiometric measurements (pot supplied from VDD)
  Int1V024,  // internal 1.024 V reference (VDD/10 measurement)
};

// Enable ADC0 with the given reference: CLK_ADC = 2.5 MHz, accumulation of 2^ADC_SAMPLES_LOG2
// conversions per reading, sample duration from config.h.
void adcPowerUp(AdcRef ref);

// One reading of the given MUXPOS input (ADC_MUXPOS_xxx_gc): the SUM of 2^ADC_SAMPLES_LOG2
// back-to-back 12-bit conversions (0..65520). Blocks for about 0.2 ms.
uint16_t adcRead(uint8_t muxpos);

// Disable ADC0 (and with it the internal reference). Zero ADC current afterwards.
void adcPowerDown();
