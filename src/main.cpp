// Night lamp firmware - entry point.
//
// megaTinyCore's main() runs init() (clock, ADC, TCA0 split mode, millis on TCB1), then setup()
// once and loop() forever. setup() first undoes what we do not want from init().

#include <Arduino.h>

#include "config.h"
#include "power.h"

void setup() {
  powerInitLowPower();
}

void loop() {
}
