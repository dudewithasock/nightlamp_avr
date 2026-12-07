#pragma once
// Pin map of the night lamp (ATtiny1626, 20-pin package: PA0-PA7, PB0-PB5, PC0-PC3).
//
// Hardware-only header: include it from the thin driver modules, never from the pure-logic modules
// (those must also build on the host for the unit tests).
//
// For every signal we name
//   *_PORT     the PORT peripheral (DIRSET/DIRCLR, PINnCTRL: pull-up, input sense, interrupt)
//   *_VPORT    the virtual port in the low I/O space; constant-mask accesses to it compile to the
//              single-cycle sbi/cbi/sbis instructions, which also makes them atomic w.r.t. ISRs
//   *_bm       the bit mask inside that port
//   *_PINCTRL  the pin's PINnCTRL register
//
// Verified against the ATtiny1626 datasheet (DS40002234) I/O multiplexing table and the
// megaTinyCore txy6 variant:
//   - TCA0 WO0/WO1/WO2 are on PB0/PB1/PB2 when PORTMUX.TCAROUTEA bits TCA00..TCA02 are 0 (default).
//     In TCA0 normal (non-split) mode only WO0..WO2 exist, which is exactly what we use.
//   - "Fully asynchronous" pins are pin 2 and pin 6 of each port. Only those can wake the chip from
//     power-down on a RISING or FALLING edge (other pins: BOTHEDGES/LEVEL only). Touch (PA2) and the
//     sunset button (PA6) are on such pins.
//   - PA4 is ADC0 input AIN4.
//   - PA0 is the UPDI pin (fuse SYSCFG0.UPDIPINCFG = UPDI) and is never touched by the firmware.
//   - Serial1 (USART1) TX defaults to PA1, which is otherwise unused, so the debug build can log there.

#include <avr/io.h>

// ---- Touch: AT42QT1010 OUT -> PA2 (fully async, wake source) --------------------------------------
#define TOUCH_PORT      PORTA
#define TOUCH_VPORT     VPORTA
#define TOUCH_bm        PIN2_bm
#define TOUCH_PINCTRL   PORTA.PIN2CTRL

// ---- Sunset button: PA6 to GND, active low (fully async, wake source) -----------------------------
#define SUNSET_BTN_PORT     PORTA
#define SUNSET_BTN_VPORT    VPORTA
#define SUNSET_BTN_bm       PIN6_bm
#define SUNSET_BTN_PINCTRL  PORTA.PIN6CTRL

// ---- Encoder push switch (optional, HAS_ENCODER_PUSH): PA3 to GND, active low ---------------------
#define ENC_PUSH_PORT     PORTA
#define ENC_PUSH_VPORT    VPORTA
#define ENC_PUSH_bm       PIN3_bm
#define ENC_PUSH_PINCTRL  PORTA.PIN3CTRL

// ---- Brightness pot: wiper on PA4 (AIN4), supply switched by PA7 ----------------------------------
#define POT_WIPER_PORT     PORTA
#define POT_WIPER_bm       PIN4_bm
#define POT_WIPER_PINCTRL  PORTA.PIN4CTRL
#define POT_WIPER_MUXPOS   ADC_MUXPOS_AIN4_gc

#define POT_SUPPLY_PORT     PORTA
#define POT_SUPPLY_VPORT    VPORTA
#define POT_SUPPLY_bm       PIN7_bm
#define POT_SUPPLY_PINCTRL  PORTA.PIN7CTRL

// ---- LED PWM: TCA0 WO0/WO1/WO2 on PB0/PB1/PB2 -> AO3400A gates (100 kohm pull-down) -------------
#define PWM_PORT      PORTB
#define PWM_VPORT     VPORTB
#define PWM_R_bm      PIN0_bm   // TCA0 WO0, compare channel 0
#define PWM_G_bm      PIN1_bm   // TCA0 WO1, compare channel 1
#define PWM_B_bm      PIN2_bm   // TCA0 WO2, compare channel 2
#define PWM_ALL_bm    (PWM_R_bm | PWM_G_bm | PWM_B_bm)
// PORTMUX.TCAROUTEA bits that must be 0 so WO0..WO2 stay on PB0..PB2 (not the PB3..PB5 alternates).
#define PWM_TCAROUTE_bm  (PORTMUX_TCA00_bm | PORTMUX_TCA01_bm | PORTMUX_TCA02_bm)

// ---- USB detect: 5 V -> 100 kohm -> PB3 -> 220 kohm -> GND (about 3.4 V when USB is present) -----
#define USB_DET_PORT     PORTB
#define USB_DET_VPORT    VPORTB
#define USB_DET_bm       PIN3_bm
#define USB_DET_PINCTRL  PORTB.PIN3CTRL

// ---- Rotary encoder A/B: PC0/PC1 to common GND, internal pull-ups while lit -----------------------
#define ENC_PORT       PORTC
#define ENC_VPORT      VPORTC
#define ENC_A_bm       PIN0_bm
#define ENC_B_bm       PIN1_bm
#define ENC_A_PINCTRL  PORTC.PIN0CTRL
#define ENC_B_PINCTRL  PORTC.PIN1CTRL

// ---- DIP switches (sunset duration): PC2/PC3 to GND, pull-ups only while reading ------------------
#define DIP_PORT       PORTC
#define DIP_VPORT      VPORTC
#define DIP1_bm        PIN2_bm
#define DIP2_bm        PIN3_bm
#define DIP1_PINCTRL   PORTC.PIN2CTRL
#define DIP2_PINCTRL   PORTC.PIN3CTRL

// ---- Port-wide masks --------------------------------------------------------------------------------
// Pins that exist on the 20-pin package, minus PA0 (UPDI, must never be reconfigured).
#define PORTA_ALL_bm  0xFE  // PA1..PA7
#define PORTB_ALL_bm  0x3F  // PB0..PB5
#define PORTC_ALL_bm  0x0F  // PC0..PC3
