#pragma once
// On/off/stage state machine of the lamp (pure logic, host-testable).
//
//   OFF --touch--> ON(stage 1)
//   ON(n) --touch, < STAGE_WINDOW_MS after the previous touch--> ON(n % STAGE_COUNT + 1)
//   ON(n) --touch, >= STAGE_WINDOW_MS after the previous touch--> OFF
//   ON(n) --touch while touchTurnsOff is set (sunset fade running)--> OFF
//   any   --turnOff()--> OFF
//
// Time is passed in as a millis() value; all comparisons use unsigned differences, so the 49.7-day
// millis() wrap-around is harmless.

#include <stdint.h>

#include "fixed.h"

enum class UiEvent : uint8_t {
  None,
  TurnedOn,
  NextStage,
  TurnedOff,
};

class UiState {
 public:
  // One accepted touch (start of contact) at time nowMs. Returns what happened.
  UiEvent touch(uint32_t nowMs);

  // Switch off from outside (end of the sunset fade, low battery). Returns TurnedOff if the lamp
  // was on, None otherwise.
  UiEvent turnOff();

  bool isOn() const { return stage_ != 0; }

  // 0 while off, 1..STAGE_COUNT while on.
  uint8_t stage() const { return stage_; }

  // Configured level of the current stage (0 while off).
  q16_t stageLevel() const;

  // ---- Hooks for later steps ----------------------------------------------------------------------
  // Master level, multiplied into every stage (brightness pot, step 5). Kept while off.
  void setMasterLevel(q16_t level) { masterLevel_ = level; }

  // Fade factor (sunset / low-battery fade, step 9). Reset to "no fade" whenever the lamp goes off.
  void setFadeFactor(q16_t factor) { fadeFactor_ = factor; }

  // While set, any touch switches the lamp off immediately (touch during the sunset fade).
  // Reset whenever the lamp goes off.
  void setTouchTurnsOff(bool on) { touchTurnsOff_ = on; }

  // Final perceptual level of the lamp, see composeLevel() (0 while off).
  q16_t level() const;

 private:
  UiEvent switchOff();

  uint8_t stage_ = 0;
  uint32_t lastTouchMs_ = 0;
  q16_t masterLevel_ = Q16_ONE;
  q16_t fadeFactor_ = Q16_ONE;
  bool touchTurnsOff_ = false;
};

// How the level factors combine; UiState::level() uses it with its own state:
//     (LEVEL_FLOOR + (1 - LEVEL_FLOOR) x stage x master) x fade
// Monotonic in every argument, Q16_ONE everywhere gives Q16_ONE, a fade factor of 0 gives 0.
q16_t composeLevel(q16_t stageLevel, q16_t masterLevel, q16_t fadeFactor);
