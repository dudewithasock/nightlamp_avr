#pragma once
// USB presence detection on PB3 (hardware module).
//
// USB 5 V -> 100 kohm -> PB3 -> 220 kohm -> GND: about 3.4 V on PB3 with USB, 0 V without (the
// 220 kohm keeps the pin defined, so no pull-up/down is needed). Read as a digital input.
// The input buffer is only enabled while the lamp is lit (or for a one-off read): in standby the pin
// may sit at 3.4 V, which with an enabled buffer would be harmless but is not needed.

#include <stdint.h>

// PB3 parked (input buffer disabled).
void usbInit();

// Lamp switched on: input buffer on, debounced state initialised from an immediate reading so the
// current limit applies from the first frame.
void usbEnable();

// Lamp switched off: input buffer off again.
void usbDisable();

// Call on every main-loop pass while lit: polls every USB_POLL_INTERVAL_MS. True if the debounced
// state changed.
bool usbService(uint32_t nowMs);

// Debounced state (valid while enabled).
bool usbPresent();

// One immediate reading while the lamp is off (buffer enabled just for the read).
bool usbReadNow();
