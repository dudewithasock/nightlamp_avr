# nightlamp_avr

Battery-powered RGB LED night lamp on an ATtiny1626 (tinyAVR 2-series), written in C++ with
PlatformIO and megaTinyCore. See [CLAUDE.md](CLAUDE.md) for the design brief.

## Build and flash

Requirements: PlatformIO Core (or the VS Code PlatformIO extension) and an Atmel-ICE connected
to the lamp's UPDI pin (PA0), VDD and GND. The lamp must be powered (battery or bench supply)
while programming; the Atmel-ICE only senses VDD.

```sh
pio run                          # build the release firmware (env ATtiny1626)
pio run -e set_fuses -t fuses    # once per new chip: clock 20 MHz osc, BOD off, EESAVE, UPDI pin
pio run -t upload                # flash with the Atmel-ICE (avrdude -c atmelice_updi)
pio test -e native               # host unit tests of the pure logic
```

Fuses written by `set_fuses` (computed by the platform from `board_hardware.*`):

| Fuse | Value | Meaning |
|---|---|---|
| WDTCFG | 0x00 | watchdog off |
| BODCFG | 0x00 | brown-out detector off (no standby current) |
| OSCCFG | 0x02 | 20 MHz internal oscillator; the core runs it at /2 = 10 MHz |
| SYSCFG0 | 0xC5 | PA0 = UPDI, EESAVE on (EEPROM survives chip erase), no CRC |
| SYSCFG1 | 0x06 | default start-up time |
| APPEND / BOOTEND | 0x00 | no bootloader |

Other environments:

| Env | Purpose |
|---|---|
| `upload_custom` | Same firmware; avrdude called via `upload_command` (fallback). |
| `upload_xplainedmini` | `upload_protocol = xplainedmini_updi`. That programmer ID matches the mEDBG USB PID 0x2145, not the Atmel-ICE (0x2141), so it is not expected to work; kept for completeness. |
| `debug` | Adds `DEBUG_LOG` output on PA1 (Serial1 TX, 115200 8N1). Never ship this build. |
| `test_pwm` | Bench test pattern instead of the lamp logic. |
| `native` | Host unit tests (Unity). |

Upload with a specific env: `pio run -e upload_custom -t upload`.

## Measuring standby current

When the lamp is off, the MCU sits in power-down and only the touch (PA2) and sunset button (PA6)
pin interrupts can wake it. The pin-by-pin standby configuration is documented at the top of
[src/power.cpp](src/power.cpp). Expected values:

| Consumer | Standby current |
|---|---|
| ATtiny1626 in power-down (BOD, WDT, RTC off) | < 1 uA |
| AT42QT1010 touch module | ~40-50 uA |
| DW01 protection + TC4056A leakage on the battery | a few uA |

How to measure:

1. Disconnect the Atmel-ICE. Its VTref sense input and the UPDI line load the target and falsify
   the reading.
2. Put a meter in the uA range (or a uCurrent / power profiler) in series with the battery or the
   bench supply (3.7 V). Burden voltage: when the lamp switches on, it draws tens of mA, so bridge
   the meter (switch or jumper) before touching, or use a tool with automatic range switching.
3. Wait a few seconds after switching the lamp off (a pending EEPROM write takes ~4 ms, the
   QT1010 recalibrates after power-up), then read the current. This is **lamp total**.
4. Remove the touch module (or cut its supply) and measure again. This is **MCU + rest**. The
   difference is the QT1010's share. The MCU's own share should be in the low single-digit uA at
   most; if it is clearly higher, check for a pin left with an enabled input buffer on an analog
   level, a pull-up against a closed contact (encoder resting between detents, DIP switches), or
   the ADC still enabled.
5. Check the wake path: press the sunset button while the lamp is off. The MCU wakes, sees that
   the lamp is off and goes straight back to power-down, so the current must return to the value
   from step 3 or 4 right after the press.
