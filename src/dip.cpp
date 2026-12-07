#include "dip.h"

#include <Arduino.h>

#include "config.h"
#include "pins.h"

// The pull-ups are only on for the few microseconds of a read: a switch set to ON is a permanently
// closed contact, and a permanent ~35 kohm pull-up into it would cost ~100 uA.

void dipInit() {
  DIP_PORT.DIRCLR = DIP1_bm | DIP2_bm;
  DIP1_PINCTRL = PORT_ISC_INPUT_DISABLE_gc;
  DIP2_PINCTRL = PORT_ISC_INPUT_DISABLE_gc;
}

uint8_t dipRead() {
  // PULLUPEN with ISC = INTDISABLE: pull-up on, input buffer on, no interrupt.
  DIP1_PINCTRL = PORT_PULLUPEN_bm | PORT_ISC_INTDISABLE_gc;
  DIP2_PINCTRL = PORT_PULLUPEN_bm | PORT_ISC_INTDISABLE_gc;
  delayMicroseconds(DIP_SETTLE_US);
  const uint8_t in = DIP_VPORT.IN;
  dipInit();

  uint8_t on = 0;
  if (!(in & DIP1_bm)) on |= 0x01;  // closed contact pulls the pin low
  if (!(in & DIP2_bm)) on |= 0x02;
  return on;
}
