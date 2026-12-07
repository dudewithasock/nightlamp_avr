#pragma once
// Turns encoder detents into hue changes (pure logic, host-testable): step size, direction,
// acceleration and wrap-around of the colour wheel.

#include <stdint.h>

class HueControl {
 public:
  explicit HueControl(uint16_t hue) : hue_(hue) {}

  // Apply `detents` (signed, as counted by the encoder ISR since the last call) at time nowMs.
  // Each detent moves the hue by HUE_STEP_PER_DETENT, multiplied when the detents come quickly
  // (see ENC_ACCEL_* in config.h). Returns true if the hue changed.
  bool apply(int8_t detents, uint32_t nowMs);

  uint16_t hue() const { return hue_; }
  void setHue(uint16_t hue) { hue_ = hue; }

  // Forget the timing of the last detent, so the next detent is never accelerated
  // (call when the lamp is switched on).
  void resetAcceleration() { haveLast_ = false; }

 private:
  uint16_t hue_;
  uint32_t lastDetentMs_ = 0;
  bool haveLast_ = false;
};

// Acceleration multiplier for a detent that follows the previous one after `intervalMs`.
uint8_t hueAccelFactor(uint32_t intervalMs);

// Colour mode on top of the hue (HAS_ENCODER_PUSH): the encoder push toggles a warm-white mode,
// turning the encoder leaves it again.
class ColorMode {
 public:
  bool warmWhite() const { return warmWhite_; }
  void setWarmWhite(bool on) { warmWhite_ = on; }

  // Encoder push pressed: toggle between hue and warm white.
  void togglePressed() { warmWhite_ = !warmWhite_; }

  // The encoder was turned. In warm-white mode this only leaves the mode (the lamp returns to the
  // hue it showed before, which is less surprising than jumping to a hue one step further) and
  // returns true: the detents are used up. In hue mode it returns false: apply them to the hue.
  bool consumeDetents(int8_t detents);

 private:
  bool warmWhite_ = false;
};
