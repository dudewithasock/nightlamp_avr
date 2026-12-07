#pragma once
// Push buttons (hardware module), both active low with a contact to GND:
//   - sunset button on PA6: internal pull-up permanently on, falling-edge interrupt. PA6 is one of
//     the fully asynchronous pins, so a press also wakes the MCU from power-down.
//   - encoder push on PA3 (only with HAS_ENCODER_PUSH): pull-up and interrupt only while the lamp
//     is lit. PA3 is not fully asynchronous; its edge detection needs the peripheral clock, which
//     runs in idle sleep (lit) but not in power-down, so it is no wake source - and needs not be.
// The ISR only latches edges; debouncing (BUTTON_DEBOUNCE_MS) happens in the main loop.

#include <stdint.h>

// PA6: input, pull-up, falling-edge interrupt. PA3: parked.
void buttonsInit();

// Lamp switched on / off: encoder push pin (PA3) enabled / parked. No-ops without HAS_ENCODER_PUSH.
void buttonsLitEnable();
void buttonsLitDisable();

// True if a wake-capable button edge was latched and not yet collected (checked right before
// power-down).
bool buttonsEventPending();

// Drop latched edges and restart the debouncing (the lamp is off: the buttons have no function
// then, and a press from before must not count once the lamp is on).
void buttonsDiscardEvents();

// Call on every main-loop pass while the lamp is lit. True once per debounced press.
bool sunsetButtonTakePress(uint32_t nowMs);
bool encoderPushTakePress(uint32_t nowMs);  // always false without HAS_ENCODER_PUSH

// Called from the PORTA pin-change ISR with the port's interrupt flags.
void buttonsHandlePinInterrupt(uint8_t portaFlags);
