#include "debounce.h"

bool RetriggerFilter::accept(uint32_t nowMs) {
  if (!armed_ && nowMs - lastMs_ < holdOffMs_) {
    return false;
  }
  armed_ = false;
  lastMs_ = nowMs;
  return true;
}

bool LevelDebouncer::update(bool level) {
  if (level == state_) {
    run_ = 0;
    return false;
  }
  if (++run_ < count_) return false;
  state_ = level;
  run_ = 0;
  return true;
}

bool ButtonDebouncer::update(bool edge, bool down, uint32_t nowMs) {
  switch (state_) {
    case State::Idle:
      if (edge) {
        state_ = State::Confirming;
        sinceMs_ = nowMs;
      }
      return false;

    case State::Confirming:
      if (edge) sinceMs_ = nowMs;  // still bouncing: restart the stability time
      if (!down) {
        state_ = State::Idle;      // a glitch or bounce that ended up released
        return false;
      }
      if (nowMs - sinceMs_ >= debounceMs_) {
        state_ = State::Held;
        return true;
      }
      return false;

    case State::Held:
      if (!down) {
        state_ = State::Releasing;
        sinceMs_ = nowMs;
      }
      return false;

    case State::Releasing:
      if (down) {
        state_ = State::Held;      // release bounce
      } else if (nowMs - sinceMs_ >= debounceMs_) {
        state_ = State::Idle;
      }
      return false;
  }
  return false;
}
