#include "buttons.h"

#include <Arduino.h>

#include "pins.h"

namespace {

volatile bool s_sunsetEdge = false;

}  // namespace

void buttonsInit() {
  SUNSET_BTN_PORT.DIRCLR = SUNSET_BTN_bm;
  // Pull-up on: the button is normally open, so the pull-up only conducts while it is pressed.
  // FALLING = press. PA6 is fully asynchronous, so this edge wakes the chip from power-down.
  SUNSET_BTN_PINCTRL = PORT_PULLUPEN_bm | PORT_ISC_FALLING_gc;
  SUNSET_BTN_VPORT.INTFLAGS = SUNSET_BTN_bm;
  s_sunsetEdge = false;
}

bool buttonsEventPending() {
  return s_sunsetEdge;
}

void buttonsDiscardEvents() {
  s_sunsetEdge = false;  // single-byte write: atomic on the AVR
}

void buttonsHandlePinInterrupt(uint8_t portaFlags) {
  if (portaFlags & SUNSET_BTN_bm) s_sunsetEdge = true;
}
