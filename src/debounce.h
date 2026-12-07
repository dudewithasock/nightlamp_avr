#pragma once
// Input filtering helpers (pure logic, host-testable). The drivers feed them edges/levels together
// with a millis() timestamp; all intervals use unsigned differences (millis() wrap-safe).

#include <stdint.h>

// Accepts an edge only if the previous accepted edge is at least holdOffMs old.
// For inputs that are already clean (the QT1010 debounces internally) but may re-trigger.
class RetriggerFilter {
 public:
  explicit RetriggerFilter(uint16_t holdOffMs) : holdOffMs_(holdOffMs) {}

  // An edge arrived at nowMs. True if it counts as a new event.
  bool accept(uint32_t nowMs);

  // Forget the history: the next edge is accepted whatever the timestamps say. Needed after
  // power-down, because millis() does not advance while the MCU sleeps.
  void reset() { armed_ = true; }

 private:
  uint16_t holdOffMs_;
  uint32_t lastMs_ = 0;
  bool armed_ = true;  // no previous edge to compare against
};

// Debounces a polled level: a new level is accepted after it has been read `count` times in a row.
class LevelDebouncer {
 public:
  explicit LevelDebouncer(uint8_t count) : count_(count) {}

  // Take this level as the current state without debouncing (e.g. first reading after enable).
  void reset(bool level) {
    state_ = level;
    run_ = 0;
  }

  // One polled reading. Returns true if the debounced state changed.
  bool update(bool level);

  bool state() const { return state_; }

 private:
  uint8_t count_;
  uint8_t run_ = 0;  // consecutive readings that differ from state_
  bool state_ = false;
};

// Debounced press detection for a mechanical push button.
//
// A press starts with a press edge (latched by the pin interrupt) and counts once the button has
// been seen down for debounceMs without further edges. Then the button must be released (up for
// debounceMs) before the next press can count, so holding the button or release bounce never
// produce extra presses.
class ButtonDebouncer {
 public:
  explicit ButtonDebouncer(uint16_t debounceMs) : debounceMs_(debounceMs) {}

  // Call on every main-loop pass. `edge`: a press edge was latched since the last call;
  // `down`: the button is pressed right now. Returns true once per debounced press.
  bool update(bool edge, bool down, uint32_t nowMs);

  // Back to idle, e.g. when the lamp is switched on (presses while off are meaningless).
  void reset() { state_ = State::Idle; }

 private:
  enum class State : uint8_t { Idle, Confirming, Held, Releasing };

  uint16_t debounceMs_;
  uint32_t sinceMs_ = 0;
  State state_ = State::Idle;
};
