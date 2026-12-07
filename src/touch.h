#pragma once
// Touch input from the AT42QT1010 module on PA2 (hardware module).
//
// One event per touch start (the inactive -> active edge of QT1010 OUT). The pin interrupt only sets
// a flag; the main loop collects it with touchTakeEvent(), which also drops re-triggers.

#include <stdint.h>

// PA2 as input (the QT1010 drives OUT push-pull, so no pull-up) with an edge interrupt on the touch
// start. PA2 is fully asynchronous, so this edge also wakes the MCU from power-down.
void touchInit();

// True once for every accepted touch since the last call.
bool touchTakeEvent(uint32_t nowMs);

// True if a touch edge was latched and not yet collected (checked right before power-down).
bool touchEventPending();

// Accept the next touch regardless of the re-trigger time. Call before power-down: millis() stands
// still while asleep, so a wake-up touch could otherwise look like a re-trigger of the last touch.
void touchResetRetrigger();

// Called from the PORTA pin-change ISR when the touch pin's interrupt flag is set.
void touchHandlePinInterrupt();
