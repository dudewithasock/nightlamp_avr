#include "touch.h"

#include <Arduino.h>
#include <util/atomic.h>

#include "config.h"
#include "debounce.h"
#include "pins.h"

namespace {

volatile bool s_touchPending = false;  // set by the ISR, cleared by touchTakeEvent()
RetriggerFilter s_retrigger(TOUCH_RETRIGGER_MS);

// PINnCTRL.ISC: interrupt on the edge that starts a touch. RISING/FALLING only work in power-down
// on the fully asynchronous pins (Px2, Px6) - PA2 is one of them.
constexpr uint8_t TOUCH_EDGE_ISC = TOUCH_ACTIVE_HIGH ? PORT_ISC_RISING_gc : PORT_ISC_FALLING_gc;

}  // namespace

void touchInit() {
  TOUCH_PORT.DIRCLR = TOUCH_bm;
  TOUCH_PINCTRL = TOUCH_EDGE_ISC;  // no PULLUPEN: QT1010 OUT is push-pull
  TOUCH_VPORT.INTFLAGS = TOUCH_bm;  // drop an edge that may have been latched during start-up
  s_touchPending = false;
}

bool touchTakeEvent(uint32_t nowMs) {
  bool pending;
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    pending = s_touchPending;
    s_touchPending = false;
  }
  return pending && s_retrigger.accept(nowMs);
}

bool touchEventPending() {
  return s_touchPending;
}

void touchResetRetrigger() {
  s_retrigger.reset();
}

void touchHandlePinInterrupt() {
  s_touchPending = true;
}
