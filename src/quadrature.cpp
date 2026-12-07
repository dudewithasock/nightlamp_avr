#include "quadrature.h"

namespace {

// States of the full-step table. START is the detent (both pins high).
enum : uint8_t {
  START = 0,
  FWD_FINAL = 1,   // forward: 00 -> 10 seen, waiting for 11
  FWD_BEGIN = 2,   // forward: 11 -> 01 seen
  FWD_NEXT = 3,    // forward: 01 -> 00 seen
  BWD_BEGIN = 4,   // backward: 11 -> 10 seen
  BWD_FINAL = 5,   // backward: 00 -> 01 seen, waiting for 11
  BWD_NEXT = 6,    // backward: 10 -> 00 seen
};

constexpr uint8_t EMIT_FWD = 0x10;
constexpr uint8_t EMIT_BWD = 0x20;
constexpr uint8_t STATE_MASK = 0x0F;

// TABLE[state][ab] = next state, optionally with an EMIT flag. Columns: ab = 00, 01, 10, 11.
// Note: the table lives in flash (const data on tinyAVR) and is read from the encoder ISR.
constexpr uint8_t TABLE[7][4] = {
    /* START     */ {START, FWD_BEGIN, BWD_BEGIN, START},
    /* FWD_FINAL */ {FWD_NEXT, START, FWD_FINAL, START | EMIT_FWD},
    /* FWD_BEGIN */ {FWD_NEXT, FWD_BEGIN, START, START},
    /* FWD_NEXT  */ {FWD_NEXT, FWD_BEGIN, FWD_FINAL, START},
    /* BWD_BEGIN */ {BWD_NEXT, START, BWD_BEGIN, START},
    /* BWD_FINAL */ {BWD_NEXT, BWD_FINAL, START, START | EMIT_BWD},
    /* BWD_NEXT  */ {BWD_NEXT, BWD_FINAL, BWD_BEGIN, START},
};

}  // namespace

int8_t QuadratureDecoder::update(uint8_t ab) {
  const uint8_t next = TABLE[state_ & STATE_MASK][ab & 0x03];
  state_ = next & STATE_MASK;
  if (next & EMIT_FWD) return 1;
  if (next & EMIT_BWD) return -1;
  return 0;
}
