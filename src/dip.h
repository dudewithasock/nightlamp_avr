#pragma once
// DIP switches on PC2/PC3 (hardware module). Contacts to GND, read with the internal pull-ups.

#include <stdint.h>

// Pins parked: no pull-up, input buffer disabled. A closed switch then draws no current.
void dipInit();

// Pull-ups on, wait DIP_SETTLE_US, read, pull-ups off again. Returns bit 0 = DIP 1 ON (closed),
// bit 1 = DIP 2 ON. Takes ~15 us.
uint8_t dipRead();
