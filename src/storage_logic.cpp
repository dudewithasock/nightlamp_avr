#include "storage_logic.h"

namespace {

// High nibble: marker, low nibble: layout version. An erased EEPROM (0xFF) or a different layout
// never matches, so it falls back to the defaults instead of misreading old data.
constexpr uint8_t SLOT_MAGIC = 0xA1;
constexpr uint8_t RESERVED = 0xFF;

}  // namespace

uint8_t crc8(const uint8_t* data, uint8_t len) {
  uint8_t crc = 0;
  while (len--) {
    crc ^= *data++;
    for (uint8_t bit = 0; bit < 8; ++bit) {
      crc = (crc & 0x80) ? static_cast<uint8_t>((crc << 1) ^ 0x07) : static_cast<uint8_t>(crc << 1);
    }
  }
  return crc;
}

void encodeSlot(const Settings& s, uint8_t seq, uint8_t out[SLOT_SIZE]) {
  out[0] = SLOT_MAGIC;
  out[1] = seq;
  out[2] = static_cast<uint8_t>(s.hue);
  out[3] = static_cast<uint8_t>(s.hue >> 8);
  out[4] = s.flags;
  out[5] = RESERVED;
  out[6] = RESERVED;
  out[7] = crc8(out, SLOT_SIZE - 1);
}

bool decodeSlot(const uint8_t in[SLOT_SIZE], Settings* s, uint8_t* seq) {
  if (in[0] != SLOT_MAGIC) return false;
  if (crc8(in, SLOT_SIZE - 1) != in[7]) return false;
  *seq = in[1];
  s->hue = static_cast<uint16_t>(in[2] | (in[3] << 8));
  s->flags = in[4];
  return true;
}

RingState findNewest(const uint8_t* ring) {
  RingState best{false, 0, 0, {0, 0}};
  for (uint8_t i = 0; i < STORAGE_SLOT_COUNT; ++i) {
    Settings s;
    uint8_t seq;
    if (!decodeSlot(ring + i * SLOT_SIZE, &s, &seq)) continue;
    // Serial-number arithmetic: the valid slots hold at most STORAGE_SLOT_COUNT consecutive
    // sequence numbers, far less than half of the 8-bit range, so "newer" survives the 255 -> 0 wrap.
    if (!best.found || static_cast<int8_t>(seq - best.seq) > 0) {
      best = {true, i, seq, s};
    }
  }
  return best;
}

uint8_t nextSlotIndex(const RingState& r) {
  return r.found ? static_cast<uint8_t>((r.index + 1) % STORAGE_SLOT_COUNT) : 0;
}

uint8_t nextSequence(const RingState& r) {
  return r.found ? static_cast<uint8_t>(r.seq + 1) : 0;
}
