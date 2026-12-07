#pragma once
// Low-power housekeeping (hardware module).

// Bring every pin and every peripheral that megaTinyCore's init() switched on into its lowest-power
// state. Call first thing in setup(); the drivers then claim and configure their own pins.
void powerInitLowPower();
