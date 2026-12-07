#include "pwm.h"

#include <Arduino.h>

#include "config.h"
#include "pins.h"

// TCA0 register usage (ATtiny1626 datasheet, TCA "Normal Mode (Single Mode)"):
//   CTRLA     CLKSEL = DIV1 (10 MHz), ENABLE
//   CTRLB     WGMODE = SINGLESLOPE; CMPnEN hands pin WOn to the waveform generator
//   CTRLE     LUPD (lock update): while set, CMPnBUF -> CMPn transfers are held back
//   PER       TOP of the counter (counts 0..PER, then wraps = UPDATE event)
//   CMPnBUF   double-buffered compare values, copied to CMPn at UPDATE (counter wrap)
// Single-slope PWM: WOn is set at BOTTOM and cleared when CNT == CMPn.

namespace {

constexpr uint16_t PWM_TOP = PWM_MAX;               // counter TOP -> PWM_TOP + 1 counts per period
constexpr uint16_t CMP_ALWAYS_ON = PWM_TOP + 1;     // never matched -> output stays set all period
constexpr uint8_t CMP_EN_ALL = TCA_SINGLE_CMP0EN_bm | TCA_SINGLE_CMP1EN_bm | TCA_SINGLE_CMP2EN_bm;

uint16_t s_duty[3];      // last requested duties (R, G, B)
bool s_running = false;  // TCA0 enabled

uint16_t compareValueFor(uint16_t duty) {
  if (duty >= PWM_MAX) {
    // CMP = TOP would still clear the output for the last count of every period (4095/4096).
    // A compare value above TOP is never reached, so the output stays high: real 100 %.
    return CMP_ALWAYS_ON;
  }
  // duty == 0 also lands here as CMP = 0. Whether the hardware emits a one-clock spike for CMP = 0
  // does not matter: zero-duty channels have their compare output disabled (see updateOutputs()).
  return duty;
}

// Hand each pin to the timer (CMPnEN = 1) or back to the port (CMPnEN = 0, PORT.OUT = 0 -> low).
// Zero duty is done with the port instead of the timer so that "off" is guaranteed glitch-free.
void updateOutputs() {
  uint8_t enable = 0;
  if (s_running) {
    if (s_duty[0] != 0) enable |= TCA_SINGLE_CMP0EN_bm;
    if (s_duty[1] != 0) enable |= TCA_SINGLE_CMP1EN_bm;
    if (s_duty[2] != 0) enable |= TCA_SINGLE_CMP2EN_bm;
  }
  // Only main-loop code writes CTRLB (no ISR), so this read-modify-write cannot race.
  TCA0.SINGLE.CTRLB = (TCA0.SINGLE.CTRLB & ~CMP_EN_ALL) | enable;
}

}  // namespace

void pwmInit() {
  // Stop TCA0, hard-reset it (this also clears split mode) and mark it as user-owned so that
  // megaTinyCore's analogWrite()/digitalWrite() never touch it again.
  takeOverTCA0();

  // PORTMUX: WO0..WO2 on their default pins PB0..PB2 (not the PB3..PB5 alternates).
  PORTMUX.TCAROUTEA &= ~PWM_TCAROUTE_bm;

  // Gate pins: outputs driving low. While a compare channel is disabled the port drives the pin,
  // so OUT = 0 is the "LED off" level. Output low also sinks into the external 100 kohm pull-down's
  // ground, i.e. zero static current. The input buffers stay disabled (set by powerInitLowPower).
  PWM_VPORT.OUT &= ~PWM_ALL_bm;
  PWM_VPORT.DIR |= PWM_ALL_bm;

  TCA0.SINGLE.CTRLB = TCA_SINGLE_WGMODE_SINGLESLOPE_gc;  // all CMPnEN = 0 for now
  TCA0.SINGLE.PER = PWM_TOP;
  TCA0.SINGLE.CMP0 = 0;
  TCA0.SINGLE.CMP1 = 0;
  TCA0.SINGLE.CMP2 = 0;
  TCA0.SINGLE.CNT = 0;
  TCA0.SINGLE.INTCTRL = 0;                     // no interrupts needed, the hardware does everything
  TCA0.SINGLE.CTRLA = TCA_SINGLE_CLKSEL_DIV1_gc;  // 10 MHz, not enabled yet

  s_duty[0] = s_duty[1] = s_duty[2] = 0;
  s_running = false;
}

void pwmEnable() {
  if (s_running) return;
  TCA0.SINGLE.CNT = 0;
  TCA0.SINGLE.CTRLA = TCA_SINGLE_CLKSEL_DIV1_gc | TCA_SINGLE_ENABLE_bm;
  s_running = true;
  updateOutputs();
}

void pwmOff() {
  // Order matters: first give the pins back to the port (instantly low), then stop the timer.
  // Stopping first could freeze a high output for as long as the timer stays stopped.
  s_running = false;
  s_duty[0] = s_duty[1] = s_duty[2] = 0;
  updateOutputs();
  TCA0.SINGLE.CTRLA = TCA_SINGLE_CLKSEL_DIV1_gc;  // ENABLE = 0, TCA0 draws no clock any more

  // With the timer stopped no UPDATE happens, so clear both the buffers and the active compare
  // registers. A channel switched on again later then starts from an "output low" state instead of
  // replaying a stale, possibly large, duty for the rest of its first period.
  TCA0.SINGLE.CMP0BUF = 0;
  TCA0.SINGLE.CMP1BUF = 0;
  TCA0.SINGLE.CMP2BUF = 0;
  TCA0.SINGLE.CMP0 = 0;
  TCA0.SINGLE.CMP1 = 0;
  TCA0.SINGLE.CMP2 = 0;
  PWM_VPORT.OUT &= ~PWM_ALL_bm;
}

void pwmSet(uint16_t r, uint16_t g, uint16_t b) {
  s_duty[0] = r > PWM_MAX ? PWM_MAX : r;
  s_duty[1] = g > PWM_MAX ? PWM_MAX : g;
  s_duty[2] = b > PWM_MAX ? PWM_MAX : b;

  // LUPD holds back the buffer-to-compare transfer while we write the three buffers, so all
  // channels switch at the same UPDATE (start of a period) and never show a half-updated colour.
  TCA0.SINGLE.CTRLESET = TCA_SINGLE_LUPD_bm;
  TCA0.SINGLE.CMP0BUF = compareValueFor(s_duty[0]);
  TCA0.SINGLE.CMP1BUF = compareValueFor(s_duty[1]);
  TCA0.SINGLE.CMP2BUF = compareValueFor(s_duty[2]);
  TCA0.SINGLE.CTRLECLR = TCA_SINGLE_LUPD_bm;

  updateOutputs();
}
