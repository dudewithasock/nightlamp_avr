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
