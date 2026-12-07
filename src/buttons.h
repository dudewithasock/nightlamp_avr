#pragma once
// Push buttons (hardware module): the sunset button on PA6 (active low, to GND).
//
// PA6 has its internal pull-up on permanently and a falling-edge interrupt. It is one of the fully
// asynchronous pins, so a press also wakes the MCU from power-down. The ISR only latches the edge;
// the debouncing (BUTTON_DEBOUNCE_MS) happens in the main loop with ButtonDebouncer.

#include <stdint.h>

// PA6: input, pull-up, falling-edge interrupt.
void buttonsInit();

// True if a button edge was latched and not yet collected (checked right before power-down).
bool buttonsEventPending();

// Drop latched edges and restart the debouncing (the lamp is off: the sunset button has no
// function then, and a press from before must not count once the lamp is on).
void buttonsDiscardEvents();

// Call on every main-loop pass while the lamp is lit. True once per debounced press.
bool sunsetButtonTakePress(uint32_t nowMs);

// Called from the PORTA pin-change ISR with the port's interrupt flags.
void buttonsHandlePinInterrupt(uint8_t portaFlags);
