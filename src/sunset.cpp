#include "sunset.h"

void Fade::start(uint32_t nowMs, q16_t from, uint32_t durationMs) {
  startMs_ = nowMs;
  durationMs_ = durationMs;
  from_ = from;
  active_ = true;

  // factor = from x remaining / duration needs remaining << 16, which overflows 32 bits for
  // durations above ~65 s. Instead both times are scaled down by the same power of two until the
  // duration fits 16 bits. For 60 min that is a 64 ms time grain and still 56250 distinct factor
  // values: each step is far below one PWM count, so the fade has no visible steps.
  // (A 64-bit division would do the same but costs ~1 kB of flash on the AVR.)
  shift_ = 0;
  uint32_t d = durationMs;
  while (d > 0xFFFF) {
    d >>= 1;
    ++shift_;
  }
  scaledDuration_ = static_cast<uint16_t>(d);
}

q16_t Fade::factor(uint32_t nowMs) const {
  if (!active_) return Q16_ONE;
  const uint32_t elapsed = nowMs - startMs_;  // unsigned: correct across the millis() wrap
  if (elapsed >= durationMs_ || scaledDuration_ == 0) return 0;

  const uint32_t remaining = (durationMs_ - elapsed) >> shift_;  // <= scaledDuration_
  uint32_t frac = (remaining << 16) / scaledDuration_;            // 0..65536
  if (frac > Q16_ONE) frac = Q16_ONE;
  return q16Mul(from_, static_cast<q16_t>(frac));
}

bool Fade::finished(uint32_t nowMs) const {
  return active_ && (nowMs - startMs_ >= durationMs_);
}

uint16_t shiftHueTowardsRed(uint16_t hue, uint16_t maxShift, q16_t fadeFactor) {
  // Driven by the factor, not by the elapsed time: a restarted fade continues from the current
  // factor, so the hue continues smoothly as well.
  const uint16_t shift = q16Mul(maxShift, Q16_ONE - fadeFactor);
  constexpr uint16_t HALF_TURN = 0x8000;
  if (hue <= HALF_TURN) {
    // red -> yellow -> green -> cyan side: go down towards 0
    return hue > shift ? static_cast<uint16_t>(hue - shift) : 0;
  }
  // cyan -> blue -> magenta side: go up towards 65536 (= 0)
  const uint16_t distance = static_cast<uint16_t>(0x10000 - hue);
  return shift >= distance ? 0 : static_cast<uint16_t>(hue + shift);
}
