#pragma once
// Power management (hardware module): low-power pin defaults, power-down standby while the lamp is
// off, idle sleep while it is lit. The resulting standby configuration is documented in power.cpp.

// Bring every pin and every peripheral that megaTinyCore's init() switched on into its lowest-power
// state. Call first thing in setup(); the drivers then claim and configure their own pins.
void powerInitLowPower();

// Lamp is off: put every lamp peripheral into its standby state and enter power-down until a touch
// or a sunset-button press wakes the MCU. Returns after the wake-up (the waking event is latched by
// its driver), or immediately if such an event is already pending.
void powerStandby();

// Lamp is lit: sleep in idle mode until the next interrupt. The millis() tick (TCB1, every 1 ms)
// bounds the sleep, so the main loop still runs at least once per millisecond.
void powerIdle();
