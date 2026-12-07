#pragma once
// Bench test pattern (env:test_pwm, -DTEST_PWM): replaces the lamp logic. Repeats forever:
//   1. red, green, blue, then all three: each ramps up and down through the gamma curve only
//      (no white balance) -> checks wiring, polarity and flicker at the dim end
//   2. a slow hue sweep at full level -> should look like a smooth colour wheel
//   3. a level sweep on one hue -> should look like an even brightness ramp (gamma check)
// Not part of the lamp firmware.

// One step of the pattern, from the current millis(). Call from loop(); PWM must be enabled.
void testPatternRun();
