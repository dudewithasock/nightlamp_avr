#include "power.h"

#include <Arduino.h>

#include "pins.h"

namespace {

// Make the pins in `mask` inputs with the digital input buffer disabled and no pull-up.
//
// Why: an enabled input buffer on a floating (or mid-level, e.g. analog) pin can sit near the
// switching threshold and draw shoot-through current, and every toggle costs power. With the buffer
// disabled (PINnCTRL.ISC = INPUT_DISABLE) a floating pin is harmless, so this is the datasheet's
// recommended state for unused pins. Pull-ups stay off so that no pin can source current into a
// closed contact or an external pull-down.
void parkPins(PORT_t& port, uint8_t mask) {
  port.DIRCLR = mask;
  volatile uint8_t* pinCtrl = &port.PIN0CTRL;  // PIN0CTRL..PIN7CTRL are consecutive registers
  for (uint8_t bit = 0; bit < 8; ++bit) {
    if (mask & (1u << bit)) {
      pinCtrl[bit] = PORT_ISC_INPUT_DISABLE_gc;  // also clears PULLUPEN and INVEN
    }
  }
}

}  // namespace

void powerInitLowPower() {
  // Everything except PA0 (UPDI) starts parked; each driver re-configures the pins it owns.
  // The LED MOSFET gates have their own 100 kohm pull-downs, so parked PWM pins keep the LEDs off.
  parkPins(PORTA, PORTA_ALL_bm);
  parkPins(PORTB, PORTB_ALL_bm);
  parkPins(PORTC, PORTC_ALL_bm);

  // megaTinyCore's init_ADC0() leaves ADC0 enabled in low-latency mode (ADC0.CTRLA = ENABLE|LOWLAT),
  // which keeps the ADC and its reference powered all the time. We only switch it on to sample.
  ADC0.CTRLA = 0;

  // init_TCA0() starts TCA0 in split mode for analogWrite(). We do not use analogWrite at all;
  // takeOverTCA0() stops and resets the timer and tells the core not to touch it any more.
  takeOverTCA0();
}
