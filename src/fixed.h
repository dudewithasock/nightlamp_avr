#pragma once
// Fixed-point helpers and compile-time maths (pure, header-only, host-testable).
//
// The AVR has no FPU; float maths at runtime would cost ~1-2 kB of flash and a lot of cycles.
// Everything that runs per frame uses integers. Floating point is only used inside constexpr
// functions, i.e. evaluated by the compiler to build tables and constants.

#include <stdint.h>

static_assert(__cplusplus >= 201703L, "C++17 required (constexpr loops, inline variables)");

// -----------------------------------------------------------------------------------------------------
// Q16 fractions: 0 = 0.0, 0xFFFF = 1.0 ("full"). Used for levels, factors and colour components.
// -----------------------------------------------------------------------------------------------------
using q16_t = uint16_t;
constexpr q16_t Q16_ONE = 0xFFFF;

// a * b in Q16. The "+ a" makes Q16_ONE an exact identity in both operands
// (q16Mul(x, Q16_ONE) == x and q16Mul(Q16_ONE, x) == x), so chaining "full" factors never loses
// brightness, and 0 still maps to 0. Worst case a = b = 0xFFFF stays below 2^32.
constexpr q16_t q16Mul(q16_t a, q16_t b) {
  return static_cast<q16_t>((static_cast<uint32_t>(a) * b + a) >> 16);
}

// Linear interpolation between a and b by t (Q16), exact at t = 0 and t = Q16_ONE.
constexpr q16_t q16Lerp(q16_t a, q16_t b, q16_t t) {
  return b >= a ? static_cast<q16_t>(a + q16Mul(static_cast<q16_t>(b - a), t))
                : static_cast<q16_t>(a - q16Mul(static_cast<q16_t>(a - b), t));
}

// Compile-time conversions from a real ratio (0.0..1.0) or a percentage, rounded and clamped.
constexpr q16_t q16FromRatio(double r) {
  return r <= 0.0 ? 0 : r >= 1.0 ? Q16_ONE : static_cast<q16_t>(r * Q16_ONE + 0.5);
}
constexpr q16_t q16FromPercent(double pct) { return q16FromRatio(pct / 100.0); }

// -----------------------------------------------------------------------------------------------------
// Compile-time maths. Plain series expansions, good to ~1e-7 relative (more than the 32-bit float
// "double" of avr-gcc can hold anyway). Do not call these at runtime on the AVR.
// -----------------------------------------------------------------------------------------------------
namespace cx {

constexpr double LN2 = 0.69314718055994530942;

// Natural log for x > 0: x = m * 2^k with m in [1, 2), ln(m) = 2 * atanh((m - 1) / (m + 1)).
constexpr double ln(double x) {
  int k = 0;
  while (x >= 2.0) { x /= 2.0; ++k; }
  while (x < 1.0) { x *= 2.0; --k; }
  const double z = (x - 1.0) / (x + 1.0);  // 0 <= z < 1/3 -> fast convergence
  const double z2 = z * z;
  double term = z;
  double sum = 0.0;
  for (int n = 1; n < 41; n += 2) {
    sum += term / n;
    term *= z2;
  }
  return 2.0 * sum + k * LN2;
}

// e^y: y = k * ln2 + r with r in [0, ln2), Taylor series for e^r, then scale by 2^k.
constexpr double exp(double y) {
  int k = 0;
  while (y >= LN2) { y -= LN2; ++k; }
  while (y < 0.0) { y += LN2; --k; }
  double term = 1.0;
  double sum = 1.0;
  for (int n = 1; n < 30; ++n) {
    term *= y / n;
    sum += term;
  }
  for (; k > 0; --k) sum *= 2.0;
  for (; k < 0; ++k) sum /= 2.0;
  return sum;
}

// base^e for base >= 0 (0^e = 0 for the positive exponents used here).
constexpr double pow(double base, double e) { return base <= 0.0 ? 0.0 : exp(e * ln(base)); }

constexpr double min3(double a, double b, double c) {
  return a < b ? (a < c ? a : c) : (b < c ? b : c);
}

}  // namespace cx
