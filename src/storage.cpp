#include "storage.h"

#include <Arduino.h>

#include "config.h"

// EEPROM on the tinyAVR 2-series (NVMCTRL):
//   - The 256-byte EEPROM is memory mapped at MAPPED_EEPROM_START (0x1400): reading is a plain load.
//   - Writing: stores to the mapped addresses only fill the NVM page buffer. The command
//     PAGEERASEWRITE (written to NVMCTRL.CTRLA, protected by the CCP "SPM" signature) then erases and
//     programs exactly the bytes that were loaded, in the background. NVMCTRL.STATUS.EEBUSY is set
//     until it is done (~4 ms). Our 8-byte slots lie inside one 32-byte page, so one command writes a
//     whole slot.
//   - The page buffer is shared with flash programming; we never write flash, but clear it anyway
//     (PAGEBUFCLR) so no stale byte can sneak into our write.

namespace {

RingState s_ring{false, 0, 0, {DEFAULT_HUE, 0}};  // newest slot as of the last load/save

const uint8_t* ringBase() {
  return reinterpret_cast<const uint8_t*>(MAPPED_EEPROM_START + STORAGE_EEPROM_OFFSET);
}

void waitNvmIdle() {
  while (NVMCTRL.STATUS & (NVMCTRL_EEBUSY_bm | NVMCTRL_FBUSY_bm)) {
  }
}

}  // namespace

bool storageLoad(Settings* out) {
  waitNvmIdle();
  s_ring = findNewest(ringBase());
  if (s_ring.found) {
    *out = s_ring.settings;
  } else {
    *out = Settings{DEFAULT_HUE, 0};
  }
  return s_ring.found;
}

void storageSave(const Settings& s) {
  if (s_ring.found && s_ring.settings == s) return;  // nothing new: spare the EEPROM

  uint8_t slot[SLOT_SIZE];
  const uint8_t index = nextSlotIndex(s_ring);
  const uint8_t seq = nextSequence(s_ring);
  encodeSlot(s, seq, slot);

  // A previous write may still be running; the page buffer must not be touched until it is done.
  waitNvmIdle();
  _PROTECTED_WRITE_SPM(NVMCTRL.CTRLA, NVMCTRL_CMD_PAGEBUFCLR_gc);
  waitNvmIdle();
  volatile uint8_t* dst =
      reinterpret_cast<volatile uint8_t*>(MAPPED_EEPROM_START + STORAGE_EEPROM_OFFSET + index * SLOT_SIZE);
  for (uint8_t i = 0; i < SLOT_SIZE; ++i) dst[i] = slot[i];
  _PROTECTED_WRITE_SPM(NVMCTRL.CTRLA, NVMCTRL_CMD_PAGEERASEWRITE_gc);

  s_ring = {true, index, seq, s};
}

bool storageBusy() {
  return NVMCTRL.STATUS & NVMCTRL_EEBUSY_bm;
}
