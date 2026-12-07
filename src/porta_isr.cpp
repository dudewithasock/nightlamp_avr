// PORTA pin-change interrupt (hardware module).
//
// All pins of a port share one interrupt vector (PORTA_PORT_vect). VPORTA.INTFLAGS has one bit per
// pin whose PINnCTRL.ISC selects an interrupt; the bits are cleared by writing 1. This file reads
// them once and dispatches to the drivers. The handlers only record the event; all timing and
// decisions happen in the main loop, which keeps the ISR short and the logic testable.
//
// We define the vector ourselves instead of using attachInterrupt(): megaTinyCore's dispatcher costs
// far more cycles per interrupt, and as long as attachInterrupt() is never called its own PORTx
// vectors are not linked in, so there is no conflict.

#include <Arduino.h>

#include "buttons.h"
#include "pins.h"
#include "touch.h"

ISR(PORTA_PORT_vect) {
  const uint8_t flags = VPORTA.INTFLAGS;
  VPORTA.INTFLAGS = flags;  // acknowledge exactly what we are about to handle

  if (flags & TOUCH_bm) touchHandlePinInterrupt();
  buttonsHandlePinInterrupt(flags);
}
