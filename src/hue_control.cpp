#include "hue_control.h"

#include "config.h"

bool ColorMode::consumeDetents(int8_t detents) {
  if (detents == 0 || !warmWhite_) return false;
  warmWhite_ = false;
  return true;
}

uint8_t hueAccelFactor(uint32_t intervalMs) {
  if (intervalMs < ENC_ACCEL_FAST_MS) return ENC_ACCEL_FAST_FACTOR;
  if (intervalMs < ENC_ACCEL_MS) return ENC_ACCEL_FACTOR;
  return 1;
}

bool HueControl::apply(int8_t detents, uint32_t nowMs) {
  if (detents == 0) return false;

  const bool forward = (detents > 0) != ENCODER_REVERSED;
  uint8_t count = detents > 0 ? detents : -detents;

  // The first detent of this batch is timed against the previous detent. Any further detents of
  // the same batch arrived within one main-loop pass (< ~1 ms), i.e. the knob is spun fast.
  uint32_t interval = haveLast_ ? nowMs - lastDetentMs_ : UINT32_MAX;
  uint16_t delta = 0;
  for (; count > 0; --count) {
    delta += HUE_STEP_PER_DETENT * hueAccelFactor(interval);  // wraps mod 65536 = whole turns
    interval = 0;
  }
  lastDetentMs_ = nowMs;
  haveLast_ = true;

  // uint16_t arithmetic wraps around at 65536, which is exactly one turn of the colour wheel.
  const uint16_t old = hue_;
  hue_ = forward ? static_cast<uint16_t>(hue_ + delta) : static_cast<uint16_t>(hue_ - delta);
  return hue_ != old;
}
