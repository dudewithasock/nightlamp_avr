#include "adc.h"

#include <Arduino.h>

#include "config.h"

// ADC0 of the tinyAVR 2-series (12-bit SAR with accumulator), registers used:
//   CTRLA    ENABLE, LOWLAT (keep the ADC powered between the conversions of one reading)
//   CTRLB    PRESC: CLK_ADC = CLK_PER / n
//   CTRLC    REFSEL (VDD / internal 1.024 V ...), TIMEBASE = CLK_PER cycles per microsecond
//            (the ADC times its own start-up and the reference settling with it)
//   CTRLE    SAMPDUR: sample duration in CLK_ADC cycles
//   CTRLF    SAMPNUM: number of accumulated conversions (log2)
//   COMMAND  MODE = BURST (SAMPNUM conversions back-to-back, summed into RESULT), START
//   MUXPOS   input selection
//   RESULT   32-bit accumulated result; INTFLAGS.RESRDY when done

namespace {

// CLK_ADC must stay <= 3 MHz when an internal reference is used; 10 MHz / 4 = 2.5 MHz.
constexpr uint8_t ADC_PRESC = ADC_PRESC_DIV4_gc;
constexpr uint32_t ADC_CLOCK_HZ = F_CPU / 4;
static_assert(ADC_CLOCK_HZ <= 3000000UL, "CLK_ADC too fast for the internal reference");

// TIMEBASE = ceil(F_CPU / 1 MHz), field position from the device header.
constexpr uint8_t ADC_TIMEBASE = static_cast<uint8_t>(((F_CPU + 999999UL) / 1000000UL) << ADC_TIMEBASE_gp);

// The burst result must fit the uint16_t return value: 2^n x 4095 <= 65535.
static_assert(ADC_SAMPLES_LOG2 <= 4, "accumulated result would overflow 16 bits");

}  // namespace

void adcPowerUp(AdcRef ref) {
  ADC0.CTRLA = 0;  // configuration registers may only change while the ADC is disabled
  ADC0.CTRLB = ADC_PRESC;
  ADC0.CTRLC = (ref == AdcRef::Int1V024 ? ADC_REFSEL_1024MV_gc : ADC_REFSEL_VDD_gc) | ADC_TIMEBASE;
  ADC0.CTRLD = 0;                         // no window comparator
  ADC0.CTRLE = ADC_SAMPLE_DURATION_CLKS;  // SAMPDUR
  ADC0.CTRLF = ADC_SAMPLES_LOG2;          // SAMPNUM (value = log2 of the sample count), no FREERUN
  ADC0.PGACTRL = 0;                       // gain amplifier off, inputs go straight to the ADC
  ADC0.INTCTRL = 0;                       // polled, no interrupt
  ADC0.CTRLA = ADC_ENABLE_bm | ADC_LOWLAT_bm;
}

uint16_t adcRead(uint8_t muxpos) {
  ADC0.MUXPOS = muxpos;  // VIA = ADC (bits 7:6 = 0): no PGA
  ADC0.INTFLAGS = ADC_RESRDY_bm;
  ADC0.COMMAND = ADC_MODE_BURST_gc | ADC_START_IMMEDIATE_gc;
  while (!(ADC0.INTFLAGS & ADC_RESRDY_bm)) {
    // ~0.2 ms busy wait; too short for sleeping in between to be worth the complexity
  }
  return static_cast<uint16_t>(ADC0.RESULT);
}

void adcPowerDown() {
  ADC0.CTRLA = 0;
}
