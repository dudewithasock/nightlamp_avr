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
