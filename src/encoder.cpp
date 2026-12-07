#include "encoder.h"

#include <Arduino.h>
#include <util/atomic.h>

#include "config.h"
#include "pins.h"
#include "quadrature.h"

namespace {

QuadratureDecoder s_decoder;      // only touched by the ISR while enabled
volatile int8_t s_detents = 0;    // written by the ISR, read-and-cleared by the main loop

// Current pin levels as ab = (B << 1) | A for the decoder.
inline uint8_t readAB() {
  const uint8_t in = ENC_VPORT.IN;
  return static_cast<uint8_t>(((in & ENC_B_bm) ? 2 : 0) | ((in & ENC_A_bm) ? 1 : 0));
}

}  // namespace

void encoderInit() {
  ENC_PORT.DIRCLR = ENC_A_bm | ENC_B_bm;
  encoderDisable();
}

void encoderEnable() {
  // Pull-ups on with the interrupt still off (ISC = INTDISABLE keeps the input buffer on), give the
  // lines a moment to rise, then start the decoder from the rest state and drop any flags the rising
  // lines may have latched. Only then enable the pin-change interrupts on both edges: the decoder
  // needs to see every transition of either contact.
  ENC_A_PINCTRL = PORT_PULLUPEN_bm | PORT_ISC_INTDISABLE_gc;
  ENC_B_PINCTRL = PORT_PULLUPEN_bm | PORT_ISC_INTDISABLE_gc;
  delayMicroseconds(ENC_PULLUP_SETTLE_US);

  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    s_decoder.reset();
    s_detents = 0;
    ENC_VPORT.INTFLAGS = ENC_A_bm | ENC_B_bm;
    ENC_A_PINCTRL = PORT_PULLUPEN_bm | PORT_ISC_BOTHEDGES_gc;
    ENC_B_PINCTRL = PORT_PULLUPEN_bm | PORT_ISC_BOTHEDGES_gc;
  }
}

void encoderDisable() {
  // INPUT_DISABLE: no interrupt, no input buffer (a floating line costs nothing), PULLUPEN cleared.
  ENC_A_PINCTRL = PORT_ISC_INPUT_DISABLE_gc;
  ENC_B_PINCTRL = PORT_ISC_INPUT_DISABLE_gc;
  ENC_VPORT.INTFLAGS = ENC_A_bm | ENC_B_bm;
}

int8_t encoderTakeDetents() {
  int8_t d;
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    d = s_detents;
    s_detents = 0;
  }
  return d;
}

// PORTC pin-change interrupt: only the encoder uses interrupts on port C (the DIP switch pins never
// enable one). Reading the pins right here, as close to the edge as possible, gives the decoder the
// state it needs; the table copes with bounce.
ISR(PORTC_PORT_vect) {
  const uint8_t flags = ENC_VPORT.INTFLAGS;
  ENC_VPORT.INTFLAGS = flags;
  if (flags & (ENC_A_bm | ENC_B_bm)) {
    const int8_t step = s_decoder.update(readAB());
    const int8_t d = s_detents;
    // Saturate instead of wrapping if the main loop ever falls behind (it collects every ~1 ms).
    if ((step > 0 && d < INT8_MAX) || (step < 0 && d > INT8_MIN)) {
      s_detents = d + step;
    }
  }
}
