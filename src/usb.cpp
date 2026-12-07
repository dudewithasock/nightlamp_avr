#include "usb.h"

#include <Arduino.h>

#include "config.h"
#include "debounce.h"
#include "pins.h"

namespace {

LevelDebouncer s_usb(USB_DEBOUNCE_POLLS);
uint32_t s_lastPollMs = 0;

inline bool readPin() {
  return USB_DET_VPORT.IN & USB_DET_bm;
}

// Input buffer on (no pull-up, no interrupt). The pin value passes a 2-stage synchroniser, so a
// read right after enabling the buffer needs a few cycles of patience.
void bufferOn() {
  USB_DET_PINCTRL = PORT_ISC_INTDISABLE_gc;
  __asm__ __volatile__("nop\n\tnop\n\tnop\n\tnop");
}

}  // namespace

void usbInit() {
  USB_DET_PORT.DIRCLR = USB_DET_bm;
  usbDisable();
}

void usbEnable() {
  bufferOn();
  s_usb.reset(readPin());
  s_lastPollMs = millis();
}

void usbDisable() {
  USB_DET_PINCTRL = PORT_ISC_INPUT_DISABLE_gc;
}

bool usbService(uint32_t nowMs) {
  if (nowMs - s_lastPollMs < USB_POLL_INTERVAL_MS) return false;
  s_lastPollMs = nowMs;
  return s_usb.update(readPin());
}

bool usbPresent() {
  return s_usb.state();
}

bool usbReadNow() {
  bufferOn();
  const bool present = readPin();
  usbDisable();
  return present;
}
