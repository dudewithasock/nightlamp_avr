#include "buttons.h"

#include <Arduino.h>
#include <util/atomic.h>

#include "config.h"
#include "debounce.h"
#include "pins.h"

namespace {

volatile bool s_sunsetEdge = false;
ButtonDebouncer s_sunsetDebounce(BUTTON_DEBOUNCE_MS);

#if HAS_ENCODER_PUSH
volatile bool s_pushEdge = false;
ButtonDebouncer s_pushDebounce(BUTTON_DEBOUNCE_MS);
#endif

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
  buttonsLitDisable();
}

void buttonsLitEnable() {
#if HAS_ENCODER_PUSH
  ENC_PUSH_PORT.DIRCLR = ENC_PUSH_bm;
  ENC_PUSH_PINCTRL = PORT_PULLUPEN_bm | PORT_ISC_FALLING_gc;
  ENC_PUSH_VPORT.INTFLAGS = ENC_PUSH_bm;
  s_pushEdge = false;
  s_pushDebounce.reset();
#endif
}

void buttonsLitDisable() {
#if HAS_ENCODER_PUSH
  // Pull-up off in standby: no current even if the knob is held pressed or the switch is stuck.
  ENC_PUSH_PINCTRL = PORT_ISC_INPUT_DISABLE_gc;
  ENC_PUSH_VPORT.INTFLAGS = ENC_PUSH_bm;
  s_pushEdge = false;
#endif
}

bool buttonsEventPending() {
  return s_sunsetEdge;
}

void buttonsDiscardEvents() {
  s_sunsetEdge = false;  // single-byte write: atomic on the AVR
  s_sunsetDebounce.reset();
#if HAS_ENCODER_PUSH
  s_pushEdge = false;
  s_pushDebounce.reset();
#endif
}

bool sunsetButtonTakePress(uint32_t nowMs) {
  const bool down = !(SUNSET_BTN_VPORT.IN & SUNSET_BTN_bm);  // active low
  return s_sunsetDebounce.update(takeEdge(s_sunsetEdge), down, nowMs);
}

bool encoderPushTakePress(uint32_t nowMs) {
#if HAS_ENCODER_PUSH
  const bool down = !(ENC_PUSH_VPORT.IN & ENC_PUSH_bm);  // active low
  return s_pushDebounce.update(takeEdge(s_pushEdge), down, nowMs);
#else
  (void)nowMs;
  return false;
#endif
}

void buttonsHandlePinInterrupt(uint8_t portaFlags) {
  if (portaFlags & SUNSET_BTN_bm) s_sunsetEdge = true;
#if HAS_ENCODER_PUSH
  if (portaFlags & ENC_PUSH_bm) s_pushEdge = true;
#endif
}
