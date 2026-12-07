#pragma once
// Colour pipeline (pure logic, no hardware access, host-testable).
//
//   hue (0..65535 = one full turn)
//     -> RGB at full saturation, 16 bit per channel          hueToRgb()
//     -> white balance (per-channel weights)                 whiteBalance()
//     -> x level (Q16, perceptual brightness 0..1)
//     -> gamma curve -> 12-bit PWM duty                      gammaToPwm()
//     -> x per-channel scale (Q12) -> clamp to PWM_MAX       scaleDuty()   <- hook, see ChannelScale
//
// Why 16-bit RGB: the colour components are multiplied by the white-balance weight and by the level
// before gamma. At night the level is a few percent, so 8-bit components would leave only a handful
// of distinct values and the gamma curve would show visible steps. 16 bits keep the full 12-bit PWM
// resolution usable down to the dimmest level.

#include <stdint.h>

#include "fixed.h"

// Colour components before gamma, 0..0xFFFF.
struct Rgb16 {
  uint16_t r;
  uint16_t g;
  uint16_t b;
};

// PWM duties after gamma, 0..PWM_MAX.
struct Rgb12 {
  uint16_t r;
  uint16_t g;
  uint16_t b;
};

// ---- Hook: per-channel multipliers after gamma -------------------------------------------------------
// Q12 fixed point, SCALE_ONE = x1.0, up to just below x16. Applied to the duty, i.e. in the LED
// current domain, because both users are linear in current:
//   - VDD compensation (step 10): keeps the LED current constant as the battery voltage changes
//   - USB current limit (step 11): scales all three channels down by the same factor
// Combine several multipliers with scaleMul() before passing them in.
constexpr uint16_t SCALE_ONE = 4096;
struct ChannelScale {
  uint16_t r = SCALE_ONE;
  uint16_t g = SCALE_ONE;
  uint16_t b = SCALE_ONE;
};

// Product of two Q12 scales, saturating at 0xFFFF.
uint16_t scaleMul(uint16_t a, uint16_t b);

// Full-saturation, full-value colour wheel (HSV with S = V = 1). 0 = red, 21845 = green,
// 43690 = blue; wraps naturally at 65536, so hue arithmetic can just overflow.
constexpr uint16_t HUE_RED = 0;
constexpr uint16_t HUE_GREEN = 21845;
constexpr uint16_t HUE_BLUE = 43690;
Rgb16 hueToRgb(uint16_t hue);

// Apply the white-balance weights from config.h (converted to the pre-gamma domain).
Rgb16 whiteBalance(Rgb16 c);

// Perceptual level (Q16) -> PWM duty 0..PWM_MAX via the gamma table with linear interpolation.
// Monotonic, gammaToPwm(0) = 0, gammaToPwm(Q16_ONE) = PWM_MAX.
uint16_t gammaToPwm(q16_t level);

// duty x scale (Q12), rounded and clamped to PWM_MAX. A channel that is lit (duty > 0) and not
// scaled to zero stays at least at 1: limits and compensation dim the lamp, they never switch a
// dim colour component off completely.
uint16_t scaleDuty(uint16_t duty, uint16_t scaleQ12);

// Run a colour through white balance, level, gamma and the channel scale.
Rgb12 renderColor(Rgb16 color, q16_t level, const ChannelScale& scale = ChannelScale());

// Complete pipeline for a colour-wheel hue.
Rgb12 computeChannels(uint16_t hue, q16_t level, const ChannelScale& scale = ChannelScale());
