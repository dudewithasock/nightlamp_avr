#include "pot.h"

#include <Arduino.h>

#include "adc.h"
#include "config.h"
#include "pins.h"
#include "pot_curve.h"

namespace {

enum class PotPhase : uint8_t { Idle, Settling };

PotPhase s_phase = PotPhase::Idle;
uint32_t s_lastSampleMs = 0;
uint16_t s_supplyOnUs = 0;  // low 16 bits of micros() are enough for a sub-ms settle interval
PotFilter s_filter;
q16_t s_level = Q16_ONE;

void supplyOn() { POT_SUPPLY_VPORT.OUT |= POT_SUPPLY_bm; }
void supplyOff() { POT_SUPPLY_VPORT.OUT &= ~POT_SUPPLY_bm; }

// Average of the accumulated conversions, 0..4095, ratiometric to VDD.
uint16_t sampleWiper() {
  adcPowerUp(AdcRef::Vdd);
  const uint16_t sum = adcRead(POT_WIPER_MUXPOS);
  adcPowerDown();
  return sum >> ADC_SAMPLES_LOG2;
}

}  // namespace

void potInit() {
  supplyOff();
  POT_SUPPLY_VPORT.DIR |= POT_SUPPLY_bm;
  // Wiper pin: digital input buffer disabled (set by powerInitLowPower). An analog voltage in the
  // middle of the logic thresholds would otherwise make the buffer draw cross-current.
  POT_WIPER_PINCTRL = PORT_ISC_INPUT_DISABLE_gc;
}

void potEnable() {
  supplyOn();
  delayMicroseconds(POT_SETTLE_US);  // one-off at switch-on, see pot.h
  s_filter.reset(sampleWiper());
  supplyOff();
  s_level = potLevelFromRaw(s_filter.value());
  s_phase = PotPhase::Idle;
  s_lastSampleMs = millis();
}

void potDisable() {
  supplyOff();
  s_phase = PotPhase::Idle;
}

bool potService(uint32_t nowMs) {
  if (s_phase == PotPhase::Idle) {
    if (nowMs - s_lastSampleMs >= POT_SAMPLE_INTERVAL_MS) {
      supplyOn();
      s_supplyOnUs = static_cast<uint16_t>(micros());
      s_phase = PotPhase::Settling;
    }
    return false;
  }

  if (static_cast<uint16_t>(static_cast<uint16_t>(micros()) - s_supplyOnUs) < POT_SETTLE_US) {
    return false;  // try again on the next pass (the loop wakes at least every millisecond)
  }
  const uint16_t raw = sampleWiper();
  supplyOff();
  s_phase = PotPhase::Idle;
  s_lastSampleMs = nowMs;

  if (!s_filter.update(raw)) return false;
  const q16_t level = potLevelFromRaw(s_filter.value());
  if (level == s_level) return false;
  s_level = level;
  return true;
}

q16_t potLevel() {
  return s_level;
}
