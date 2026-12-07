#pragma once
// EEPROM persistence of the lamp settings (hardware module). Format and policy: storage_logic.h.

#include "storage_logic.h"

// Read the newest valid slot. Returns false (and the defaults) if the EEPROM holds no valid slot,
// e.g. on a new chip.
bool storageLoad(Settings* out);

// Write `s` to the next slot of the ring, unless it equals what is already stored. Returns at once:
// the EEPROM programs the slot in the background (~4 ms). Must not be called from an ISR.
void storageSave(const Settings& s);

// True while an EEPROM write is still in progress.
bool storageBusy();
