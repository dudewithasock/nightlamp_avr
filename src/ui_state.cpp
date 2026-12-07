#include "ui_state.h"

#include "config.h"

UiEvent UiState::touch(uint32_t nowMs) {
  if (!isOn()) {
    stage_ = 1;
    lastTouchMs_ = nowMs;
    return UiEvent::TurnedOn;
  }
  if (touchTurnsOff_) {
    return switchOff();
  }
  // Unsigned subtraction gives the right interval across a millis() wrap-around.
  if (nowMs - lastTouchMs_ < STAGE_WINDOW_MS) {
    stage_ = stage_ % STAGE_COUNT + 1;  // 1 -> 2 -> ... -> STAGE_COUNT -> 1
    lastTouchMs_ = nowMs;
    return UiEvent::NextStage;
  }
  return switchOff();
}

UiEvent UiState::turnOff() {
  return isOn() ? switchOff() : UiEvent::None;
}

UiEvent UiState::switchOff() {
  stage_ = 0;
  // A fade belongs to one "on" session; never carry it (or its touch rule) into the next one.
  fadeFactor_ = Q16_ONE;
  touchTurnsOff_ = false;
  return UiEvent::TurnedOff;
}

q16_t UiState::stageLevel() const {
  return isOn() ? STAGE_LEVELS[stage_ - 1] : 0;
}

q16_t UiState::level() const {
  return isOn() ? composeLevel(stageLevel(), masterLevel_, fadeFactor_) : 0;
}

q16_t composeLevel(q16_t stageLevel, q16_t masterLevel, q16_t fadeFactor) {
  // Stage and pot are scaled into the range above the visibility floor (see LEVEL_FLOOR), the fade
  // factor applies to the whole, so a sunset still ends at 0.
  const q16_t user = q16Mul(stageLevel, masterLevel);
  const q16_t lit = LEVEL_FLOOR + q16Mul(Q16_ONE - LEVEL_FLOOR, user);
  return q16Mul(lit, fadeFactor);
}
