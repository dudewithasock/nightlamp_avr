#pragma once
// Quadrature decoder for a mechanical rotary encoder with full-step detents
// (pure logic, host-testable).
//
// Based on Ben Buxton's state-table approach (http://www.buxtronix.net/2011/10/rotary-encoders-done-properly.html):
// a detent is only counted once the contacts have gone through the complete 4-state cycle and
// are back in the rest position. Contact bounce just moves the state machine back and forth between
// neighbouring states, and a direction change half-way returns to the start without a count.
// No time-based debouncing is needed.
//
// Input: the current pin levels as ab = (B << 1) | A, with A/B high at the detent (pull-ups,
// contacts open). Sequence for +1 ("B leads"): 11 -> 01 -> 00 -> 10 -> 11. Which physical direction
// that is depends on the encoder; ENCODER_REVERSED in config.h flips it.

#include <stdint.h>

class QuadratureDecoder {
 public:
  // Back to the rest state (call when the pins are (re-)enabled, i.e. the knob rests in a detent).
  void reset() { state_ = 0; }

  // Feed the pin levels after a pin change. Returns +1 or -1 when a full detent step completed,
  // 0 otherwise.
  int8_t update(uint8_t ab);

 private:
  uint8_t state_ = 0;
};
