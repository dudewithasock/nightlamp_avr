// Host tests for the EEPROM slot ring and the save policy (storage_logic.h).
#include <unity.h>

#include <cstring>

#include "storage_logic.h"

void setUp() {}
void tearDown() {}

// A RAM stand-in for the EEPROM ring, starting erased (0xFF) like a new chip.
struct FakeRing {
  uint8_t bytes[RING_SIZE];
  uint16_t writes[STORAGE_SLOT_COUNT] = {};
  FakeRing() { std::memset(bytes, 0xFF, sizeof bytes); }

  // Same steps as storageSave() on the target.
  void save(const Settings& s) {
    const RingState r = findNewest(bytes);
    const uint8_t index = nextSlotIndex(r);
    encodeSlot(s, nextSequence(r), bytes + index * SLOT_SIZE);
    ++writes[index];
  }
};

static void test_crc8_check_value() {
  const uint8_t msg[] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
  TEST_ASSERT_EQUAL_HEX8(0xF4, crc8(msg, sizeof msg));  // CRC-8/SMBUS check value
}

static void test_slot_round_trip() {
  uint8_t slot[SLOT_SIZE];
  encodeSlot(Settings{0xBEEF, SETTINGS_FLAG_WARM_WHITE}, 42, slot);
  Settings s{};
  uint8_t seq = 0;
  TEST_ASSERT_TRUE(decodeSlot(slot, &s, &seq));
  TEST_ASSERT_EQUAL_HEX16(0xBEEF, s.hue);
  TEST_ASSERT_EQUAL_HEX8(SETTINGS_FLAG_WARM_WHITE, s.flags);
  TEST_ASSERT_EQUAL_UINT8(42, seq);
}

static void test_any_corrupted_byte_invalidates_the_slot() {
  for (uint8_t i = 0; i < SLOT_SIZE; ++i) {
    uint8_t slot[SLOT_SIZE];
    encodeSlot(Settings{1234, 0}, 7, slot);
    slot[i] ^= 0x10;
    Settings s{};
    uint8_t seq = 0;
    TEST_ASSERT_FALSE(decodeSlot(slot, &s, &seq));
  }
}

static void test_erased_or_zeroed_eeprom_has_no_settings() {
  FakeRing ring;
  TEST_ASSERT_FALSE(findNewest(ring.bytes).found);
  std::memset(ring.bytes, 0x00, sizeof ring.bytes);
  TEST_ASSERT_FALSE(findNewest(ring.bytes).found);
}

static void test_first_save_goes_to_slot_zero() {
  FakeRing ring;
  ring.save(Settings{100, 0});
  const RingState r = findNewest(ring.bytes);
  TEST_ASSERT_TRUE(r.found);
  TEST_ASSERT_EQUAL_UINT8(0, r.index);
  TEST_ASSERT_EQUAL_UINT16(100, r.settings.hue);
}

static void test_saves_rotate_evenly_and_newest_wins_across_sequence_wrap() {
  FakeRing ring;
  const uint16_t saves = 600;  // > 2 x 256: the 8-bit sequence number wraps several times
  for (uint16_t i = 0; i < saves; ++i) {
    ring.save(Settings{i, 0});
    const RingState r = findNewest(ring.bytes);
    TEST_ASSERT_TRUE(r.found);
    TEST_ASSERT_EQUAL_UINT16(i, r.settings.hue);
  }
  for (uint8_t s = 0; s < STORAGE_SLOT_COUNT; ++s) {
    TEST_ASSERT_UINT16_WITHIN(1, saves / STORAGE_SLOT_COUNT, ring.writes[s]);
  }
}

static void test_torn_write_falls_back_to_previous_slot() {
  FakeRing ring;
  for (uint16_t i = 0; i < 20; ++i) ring.save(Settings{i, 0});
  const RingState newest = findNewest(ring.bytes);
  ring.bytes[newest.index * SLOT_SIZE + 3] ^= 0xFF;  // power lost while that slot was written
  const RingState r = findNewest(ring.bytes);
  TEST_ASSERT_TRUE(r.found);
  TEST_ASSERT_EQUAL_UINT16(18, r.settings.hue);
  // The next save overwrites the torn slot and becomes the newest again.
  ring.save(Settings{777, 0});
  TEST_ASSERT_EQUAL_UINT16(777, findNewest(ring.bytes).settings.hue);
}

static void test_save_policy() {
  SavePolicy p;
  TEST_ASSERT_FALSE(p.flushNeeded());
  TEST_ASSERT_FALSE(p.due(100000));

  p.noteChange(1000);
  TEST_ASSERT_TRUE(p.flushNeeded());
  TEST_ASSERT_FALSE(p.due(1000 + STORE_DELAY_MS - 1));
  p.noteChange(3000);  // knob turned again: the idle time starts over
  TEST_ASSERT_FALSE(p.due(1000 + STORE_DELAY_MS));
  TEST_ASSERT_TRUE(p.due(3000 + STORE_DELAY_MS));

  p.saved();
  TEST_ASSERT_FALSE(p.flushNeeded());
  TEST_ASSERT_FALSE(p.due(1000000));

  p.noteChange(0xFFFFFF00u);  // across the millis() wrap
  TEST_ASSERT_FALSE(p.due(0x00000010u));
  TEST_ASSERT_TRUE(p.due(0xFFFFFF00u + STORE_DELAY_MS));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_crc8_check_value);
  RUN_TEST(test_slot_round_trip);
  RUN_TEST(test_any_corrupted_byte_invalidates_the_slot);
  RUN_TEST(test_erased_or_zeroed_eeprom_has_no_settings);
  RUN_TEST(test_first_save_goes_to_slot_zero);
  RUN_TEST(test_saves_rotate_evenly_and_newest_wins_across_sequence_wrap);
  RUN_TEST(test_torn_write_falls_back_to_previous_slot);
  RUN_TEST(test_save_policy);
  return UNITY_END();
}
