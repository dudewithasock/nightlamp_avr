#pragma once
// Persistent settings: slot format, wear-levelling ring and save policy (pure logic, host-testable).
//
// The EEPROM holds a ring of STORAGE_SLOT_COUNT slots. Every save goes to the slot after the newest
// one, with the sequence number incremented, so the writes rotate over all slots. A slot is valid
// if its magic/version byte and its CRC-8 match. The newest valid slot wins; a slot torn by a power
// loss during the write fails its CRC and the previous one is used instead.
//
// Slot layout (8 bytes, little endian):
//   [0] magic/version  [1] sequence  [2..3] hue  [4] flags  [5..6] reserved (0xFF)  [7] CRC-8 of [0..6]

#include <stdint.h>

#include "config.h"

struct Settings {
  uint16_t hue;
  uint8_t flags;  // bit 0: warm-white mode (step 12), other bits reserved (0)

  bool operator==(const Settings& o) const { return hue == o.hue && flags == o.flags; }
  bool operator!=(const Settings& o) const { return !(*this == o); }
};

constexpr uint8_t SETTINGS_FLAG_WARM_WHITE = 0x01;

constexpr uint8_t SLOT_SIZE = 8;
constexpr uint16_t RING_SIZE = SLOT_SIZE * STORAGE_SLOT_COUNT;
static_assert(STORAGE_EEPROM_OFFSET % SLOT_SIZE == 0, "slots must not straddle EEPROM pages");
static_assert(STORAGE_EEPROM_OFFSET + RING_SIZE <= 256, "ring does not fit the 256-byte EEPROM");
static_assert(STORAGE_SLOT_COUNT >= 2 && STORAGE_SLOT_COUNT <= 64,
              "sequence numbers are compared with 8-bit serial arithmetic");

// CRC-8, polynomial 0x07, initial value 0 (CRC-8/SMBUS).
uint8_t crc8(const uint8_t* data, uint8_t len);

void encodeSlot(const Settings& s, uint8_t seq, uint8_t out[SLOT_SIZE]);

// True if the slot is valid; then *s and *seq are filled in.
bool decodeSlot(const uint8_t in[SLOT_SIZE], Settings* s, uint8_t* seq);

struct RingState {
  bool found;         // at least one valid slot
  uint8_t index;      // slot index of the newest valid slot
  uint8_t seq;        // its sequence number
  Settings settings;  // its content
};

// Scans the ring (RING_SIZE bytes; on the AVR this is the memory-mapped EEPROM).
RingState findNewest(const uint8_t* ring);

// Where the next save goes and with which sequence number (first save: slot 0, sequence 0).
uint8_t nextSlotIndex(const RingState& r);
uint8_t nextSequence(const RingState& r);

// When to save: a change is saved once it has been left alone for STORE_DELAY_MS, or immediately
// when the lamp goes off (flushNeeded()).
class SavePolicy {
 public:
  // The value changed at nowMs (restarts the idle timer).
  void noteChange(uint32_t nowMs) {
    dirty_ = true;
    changedMs_ = nowMs;
  }
  // Lamp on: is it time to save?
  bool due(uint32_t nowMs) const { return dirty_ && nowMs - changedMs_ >= STORE_DELAY_MS; }
  // Lamp going off: is there anything unsaved?
  bool flushNeeded() const { return dirty_; }
  void saved() { dirty_ = false; }

 private:
  uint32_t changedMs_ = 0;
  bool dirty_ = false;
};
