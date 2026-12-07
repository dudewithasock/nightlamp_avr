#include "buttons.h"

#include <Arduino.h>
#include <util/atomic.h>

#include "config.h"
#include "debounce.h"
#include "pins.h"

namespace {

volatile bool s_sunsetEdge = false;
ButtonDebouncer s_sunsetDebounce(BUTTON_DEBOUNCE_MS);

bool takeEdge(volatile bool& flag) {
  bool edge;
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    edge = flag;
    flag = false;
  }
  return edge;
}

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
  s_sunsetDebounce.reset();
}

bool sunsetButtonTakePress(uint32_t nowMs) {
  const bool down = !(SUNSET_BTN_VPORT.IN & SUNSET_BTN_bm);  // active low
  return s_sunsetDebounce.update(takeEdge(s_sunsetEdge), down, nowMs);
}

void buttonsHandlePinInterrupt(uint8_t portaFlags) {
  if (portaFlags & SUNSET_BTN_bm) s_sunsetEdge = true;
}
