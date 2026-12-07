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
