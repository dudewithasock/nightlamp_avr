// Power management.
//
// ===================================================================================================
// Standby (lamp off) = SLEEP MODE POWER-DOWN
// ===================================================================================================
// Clocks: OSC20M stopped, so CPU, TCA0, TCB1 (millis), ADC are all unclocked. No RTC/PIT, the
//         watchdog is off (fuse WDTCFG = 0x00) and the BOD is off (fuse BODCFG = 0x00, see
//         platformio.ini), so even the 32 kHz ULP oscillator stays off.
// Wake-up sources: only the two fully asynchronous pin interrupts below.
//
//   Pin  Function            Standby state                                        Current
//   PA0  UPDI                UPDI (fuse), internal pull-up, nothing pulls it low  0
//   PA1  unused (debug TX)   input, buffer disabled                               0
//   PA2  touch (QT1010 OUT)  input, no pull-up (OUT is push-pull), RISING edge    0  <- WAKE
//   PA3  encoder push / -    input, buffer disabled, no pull-up                   0
//   PA4  pot wiper (AIN4)    input, buffer disabled (pot unpowered: wiper at 0 V) 0
//   PA5  unused              input, buffer disabled                               0
//   PA6  sunset button       input, pull-up, FALLING edge (button normally open)  0  <- WAKE
//   PA7  pot supply          output LOW (pot unpowered)                           0
//   PB0  PWM red gate        output LOW, TCA0 stopped, compare outputs disabled   0
//   PB1  PWM green gate      output LOW                                           0
//   PB2  PWM blue gate       output LOW                                           0
//   PB3  USB detect          input, buffer disabled (divider may sit at ~3.4 V)   0
//   PB4  unused              input, buffer disabled                               0
//   PB5  unused              input, buffer disabled                               0
//   PC0  encoder A           input, buffer disabled, pull-up OFF                  0
//   PC1  encoder B           input, buffer disabled, pull-up OFF                  0
//   PC2  DIP 1               input, buffer disabled, pull-up OFF                  0
//   PC3  DIP 2               input, buffer disabled, pull-up OFF                  0
//
// Peripherals: ADC0 disabled (and with it the VREF), TCA0 disabled, AC0/USART/SPI/TWI never enabled,
// TCB0 unused, NVM idle (a pending EEPROM write is finished before sleeping).
// Expected: well below 1 uA for the MCU; the QT1010 (~40-50 uA) dominates the lamp's standby current.
//
// Why no pull-ups on the encoder/DIP pins in standby: their contacts may rest closed, and a
// closed contact behind a ~35 kohm pull-up draws ~100 uA. A floating pin with its input buffer
// disabled draws nothing.
//
// ===================================================================================================
// Lit = SLEEP MODE IDLE between main-loop passes
// ===================================================================================================
// CPU stopped, peripherals clocked: TCA0 keeps generating the PWM, TCB1 wakes the CPU every 1 ms for
// millis(), pin interrupts (touch, button, encoder) wake it immediately.

#include "power.h"

#include <Arduino.h>
#include <avr/sleep.h>

#include "adc.h"
#include "buttons.h"
#include "debug.h"
#include "encoder.h"
#include "pins.h"
#include "pot.h"
#include "pwm.h"
#include "storage.h"
#include "touch.h"
#include "usb.h"

namespace {

// Make the pins in `mask` inputs with the digital input buffer disabled and no pull-up.
//
// Why: an enabled input buffer on a floating (or mid-level, e.g. analog) pin can sit near the
// switching threshold and draw shoot-through current, and every toggle costs power. With the buffer
// disabled (PINnCTRL.ISC = INPUT_DISABLE) a floating pin is harmless, so this is the datasheet's
// recommended state for unused pins. Pull-ups stay off so that no pin can source current into a
// closed contact or an external pull-down.
void parkPins(PORT_t& port, uint8_t mask) {
  port.DIRCLR = mask;
  volatile uint8_t* pinCtrl = &port.PIN0CTRL;  // PIN0CTRL..PIN7CTRL are consecutive registers
  for (uint8_t bit = 0; bit < 8; ++bit) {
    if (mask & (1u << bit)) {
      pinCtrl[bit] = PORT_ISC_INPUT_DISABLE_gc;  // also clears PULLUPEN and INVEN
    }
  }
}

// SLPCTRL.CTRLA: SMODE selects the sleep mode, SEN allows the SLEEP instruction to take effect.
inline void sleepIn(uint8_t mode) {
  SLPCTRL.CTRLA = mode | SLPCTRL_SEN_bm;
  sleep_cpu();
  SLPCTRL.CTRLA = 0;  // SEN off again: a stray SLEEP instruction must not put us to sleep
}

}  // namespace

void powerInitLowPower() {
  // Everything except PA0 (UPDI) starts parked; each driver re-configures the pins it owns.
  // The LED MOSFET gates have their own 100 kohm pull-downs, so parked PWM pins keep the LEDs off.
  parkPins(PORTA, PORTA_ALL_bm);
  parkPins(PORTB, PORTB_ALL_bm);
  parkPins(PORTC, PORTC_ALL_bm);

  // megaTinyCore's init_ADC0() leaves ADC0 enabled in low-latency mode (ADC0.CTRLA = ENABLE|LOWLAT),
  // which keeps the ADC and its reference powered all the time. We only switch it on to sample.
  adcPowerDown();

  // TCA0 (started by init_TCA0() in split mode) is taken over and stopped by pwmInit().
}

void powerStandby() {
  // Every driver's "lamp off" state (all idempotent, so a repeated standby costs nothing).
  pwmOff();
  potDisable();
  encoderDisable();
  buttonsLitDisable();
  usbDisable();
  adcPowerDown();

  // Let a running EEPROM write finish while the clock is still running.
  while (storageBusy()) {
    sleepIn(SLPCTRL_SMODE_IDLE_gc);
  }

  // millis() stands still while asleep: make sure the wake-up touch is not taken for a re-trigger.
  touchResetRetrigger();
  DEBUG_FLUSH();

  // Race-free sleep: an interrupt arriving between the check and the SLEEP instruction would
  // otherwise be "used up" and the MCU would sleep through it until the next touch. With interrupts
  // disabled for the check, and SEI immediately followed by SLEEP (the AVR always executes the
  // instruction after SEI before serving an interrupt), a pending edge either is seen by the check
  // or wakes the MCU right after it falls asleep.
  cli();
  if (!touchEventPending() && !buttonsEventPending()) {
    SLPCTRL.CTRLA = SLPCTRL_SMODE_PDOWN_gc | SLPCTRL_SEN_bm;
    // One asm statement, so the compiler cannot schedule anything between SEI and SLEEP.
    __asm__ __volatile__("sei" "\n\t" "sleep" ::: "memory");
    SLPCTRL.CTRLA = 0;
  }
  sei();
}

void powerIdle() {
  // No race handling needed here: whatever happens, the next millis tick ends the idle sleep
  // within 1 ms.
  sleepIn(SLPCTRL_SMODE_IDLE_gc);
}
