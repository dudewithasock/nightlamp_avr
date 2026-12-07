#include "pot_curve.h"

#include "config.h"

namespace {

constexpr uint16_t ADC_MAX = 4095;
constexpr uint8_t EMA_FRAC_BITS = 4;

static_assert(2 * POT_END_DEADZONE_COUNTS < ADC_MAX, "pot dead zones swallow the whole range");

// x^POT_CURVE_EXPONENT as a 17-point table (16 segments, linear interpolation), built by the
// compiler so the exponent stays a plain config value. Lives in flash (const data on tinyAVR).
constexpr uint8_t CURVE_SEGMENT_BITS = 4;
constexpr uint8_t CURVE_POINTS = (1u << CURVE_SEGMENT_BITS) + 1;

struct CurveTable {
  q16_t v[CURVE_POINTS];
};

constexpr CurveTable makeCurve() {
  CurveTable t{};
  for (uint8_t i = 0; i < CURVE_POINTS; ++i) {
    t.v[i] = q16FromRatio(cx::pow(static_cast<double>(i) / (CURVE_POINTS - 1), POT_CURVE_EXPONENT));
  }
  return t;
}

constexpr CurveTable CURVE = makeCurve();

}  // namespace

bool PotFilter::update(uint16_t raw) {
  // EMA in 4-bit fixed point: ema += (raw - ema) / 2^POT_FILTER_SHIFT. The signed difference is
  // shifted arithmetically, so the filter also converges downwards.
  const int32_t target = static_cast<int32_t>(raw) << EMA_FRAC_BITS;
  const int32_t ema = static_cast<int32_t>(ema_) + ((target - ema_) >> POT_FILTER_SHIFT);
  ema_ = static_cast<uint16_t>(ema);
  const uint16_t filtered = (ema_ + (1u << (EMA_FRAC_BITS - 1))) >> EMA_FRAC_BITS;

  const uint16_t old = out_;
  if (filtered > out_ + POT_HYSTERESIS_COUNTS) {
    out_ = filtered - POT_HYSTERESIS_COUNTS;
  } else if (filtered + POT_HYSTERESIS_COUNTS < out_) {
    out_ = filtered + POT_HYSTERESIS_COUNTS;
  }
  return out_ != old;
}

void PotFilter::reset(uint16_t raw) {
  if (raw > ADC_MAX) raw = ADC_MAX;
  ema_ = raw << EMA_FRAC_BITS;
  out_ = raw;
}

q16_t potLevelFromRaw(uint16_t raw) {
  if (raw > ADC_MAX) raw = ADC_MAX;
  if (POT_REVERSED) raw = ADC_MAX - raw;

  // Position x in Q16 after removing the end dead zones.
  constexpr uint16_t span = ADC_MAX - 2 * POT_END_DEADZONE_COUNTS;
  uint32_t pos = raw > POT_END_DEADZONE_COUNTS ? raw - POT_END_DEADZONE_COUNTS : 0;
  if (pos > span) pos = span;
  const q16_t x = static_cast<q16_t>(pos * Q16_ONE / span);

  // Interpolating within the last segment never quite reaches its end point, so the top of the
  // travel is pinned explicitly: full pot must mean exactly full master level.
  if (x == Q16_ONE) return Q16_ONE;

  // Curve lookup with linear interpolation between the table points.
  constexpr uint8_t fracBits = 16 - CURVE_SEGMENT_BITS;
  const uint8_t idx = static_cast<uint8_t>(x >> fracBits);
  const uint16_t frac = x & ((1u << fracBits) - 1);
  const q16_t a = CURVE.v[idx];
  const q16_t b = CURVE.v[idx + 1];
  const q16_t curve = static_cast<q16_t>(a + ((static_cast<uint32_t>(b - a) * frac) >> fracBits));

  return POT_MIN_LEVEL + q16Mul(Q16_ONE - POT_MIN_LEVEL, curve);
}
