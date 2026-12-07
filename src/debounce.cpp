#include "debounce.h"

bool RetriggerFilter::accept(uint32_t nowMs) {
  if (!armed_ && nowMs - lastMs_ < holdOffMs_) {
    return false;
  }
  armed_ = false;
  lastMs_ = nowMs;
  return true;
}
