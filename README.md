# nightlamp_avr

Battery-powered RGB LED night lamp on an ATtiny1626 (tinyAVR 2-series), written in C++17 with
PlatformIO and megaTinyCore. The design brief is in [CLAUDE.md](CLAUDE.md).

## Behaviour

- **Touch** (AT42QT1010): touch while off -> on at stage 1. Touches less than 1 s after the previous
  touch step through the 3 brightness stages (3 wraps to 1). A touch after a longer pause switches off.
- **Brightness pot**: master brightness for all stages; it never switches the lamp off.
- **Rotary encoder**: turns the hue around the colour wheel (wraps), accelerates when turned fast.
  The hue is saved in EEPROM 4 s after the last change, or when the lamp goes off.
- **Sunset button**: while lit, fades the lamp to off over 5/15/30/60 min (DIP switches). Pressing
  again restarts the fade from the current brightness. A touch during the fade switches off at once.
  No effect while off.
- **Battery**: LED current is compensated for the battery voltage (constant brightness and colour from
  4.2 V down to the cutoff). Below 3.3 V for 5 s the lamp fades out within 2 s and ignores touches
  (short dim red blink) until the battery is back above 3.5 V or USB is plugged in.
- **USB**: usable while charging. Without the load-sharing FET the LED current is capped at 50 mA
  while USB is present, ramped in/out over 300 ms without colour shift.
- **Standby**: power-down; the MCU itself draws well below 1 uA, the touch module ~40-50 uA.
- Optional (`HAS_ENCODER_PUSH`): the encoder push toggles a warm-white mode; turning leaves it.

## Hardware overview

| Part | Notes |
|---|---|
| MCU | ATtiny1626, 10 MHz from the internal 20 MHz oscillator, runs directly from the battery (no regulator) |
| Power | 2x 18650 in parallel, TC4056A charger with DW01 protection, optional AO3401A load-sharing FET |
| LEDs | 6-10x 5050 RGB, one series resistor per die, each colour low-side switched by an AO3400A (100 kohm gate pull-down) |
| Touch | AT42QT1010 module, OUT push-pull, active high |
| Inputs | Brightness pot (supply switched by a GPIO), mechanical encoder (full-step detents), sunset push button, 2 DIP switches |
| USB detect | USB 5 V -> 100 kohm -> PB3 -> 220 kohm -> GND |

### Pins

All pin assignments live in [src/pins.h](src/pins.h); they were checked against the ATtiny1626
datasheet and the megaTinyCore `txy6` variant.

| Function | Pin | Configuration |
|---|---|---|
| UPDI | PA0 | UPDI (fuse), never touched by the firmware |
| (debug TX) | PA1 | Serial1 TX in the `debug` build only, otherwise unused |
| Touch OUT | PA2 | input, rising-edge interrupt; fully asynchronous pin -> wakes from power-down |
| Encoder push (optional) | PA3 | input, pull-up + falling-edge interrupt while lit |
| Pot wiper | PA4 | AIN4, digital input buffer disabled |
| (unused) | PA5, PB4, PB5 | input, buffer disabled |
| Sunset button | PA6 | input, pull-up, falling-edge interrupt; fully asynchronous -> wakes from power-down |
| Pot supply | PA7 | output, high only while sampling |
| PWM red / green / blue | PB0 / PB1 / PB2 | TCA0 WO0 / WO1 / WO2 (default PORTMUX), 12-bit single-slope PWM, 2.44 kHz |
| USB detect | PB3 | digital input, buffer enabled only while lit |
| Encoder A / B | PC0 / PC1 | pull-ups + both-edge interrupts while lit, otherwise buffer disabled |
| DIP 1 / DIP 2 | PC2 / PC3 | pull-ups only during the ~15 us read |

### Hardware notes

- **USB detect threshold:** the divider gives ~3.4 V on PB3 at 5.0 V. The input high threshold is
  0.7 x VDD, i.e. 2.9 V at VDD = 4.2 V: fine. With the load-sharing FET fitted, VDD can reach ~4.7 V
  (threshold 3.3 V) and a USB supply at the low end of its tolerance (4.75 V -> 3.27 V on PB3) is
  marginal. Consider 100 kohm / 330 kohm (3.8 V at 5 V) if you fit the FET.
- When USB is present and the battery is low, PB3 (3.4 V) can be above VDD. The 100 kohm limits the
  clamp-diode current to ~15 uA, which is harmless.
- The ATtiny1626 is specified for 10 MHz down to 2.7 V, so it runs safely down to the 3.3 V cutoff
  and below. The BOD is off to save standby current; the DW01 protects the cells.

## Firmware structure

Pure logic (no Arduino, no registers) is unit tested on the host; hardware access sits in thin
driver modules. `main.cpp` is the glue.

| Pure logic (host-tested) | Purpose |
|---|---|
| `fixed.h` | Q16 fixed point, compile-time `pow`/`exp`/`ln` for the tables |
| `color` | hue -> RGB -> white balance -> level -> gamma (constexpr table) -> per-channel scale |
| `ui_state` | off / stage 1..3 state machine, level composition (stage x pot x fade, visibility floor) |
| `debounce` | touch re-trigger filter, push-button debouncer, level debouncer |
| `pot_curve` | pot smoothing (EMA + backlash hysteresis) and log-like mapping |
| `quadrature`, `hue_control` | full-step encoder state table, hue steps with acceleration, warm-white mode |
| `storage_logic` | EEPROM slot format, CRC-8, 16-slot wear-levelling ring, save policy |
| `sunset` | fade maths (also used for the 2 s low-battery fade), optional hue shift towards red |
| `led_model` | VDD compensation, LED current estimate, USB current limiter with ramp |
| `battery` | VDD filter, low-battery lockout with hysteresis |

| Hardware drivers | Purpose |
|---|---|
| `pins.h`, `config.h` | pin map; every tunable (units in the names) |
| `pwm` | TCA0 12-bit PWM, glitch-free off/on, buffered updates |
| `adc`, `pot`, `vdd` | ADC0 helper; switched-supply pot sampling; VDD/10 vs. 1.024 V |
| `touch`, `buttons`, `dip`, `encoder`, `usb` | inputs; ISRs only latch events |
| `porta_isr.cpp` | PORTA interrupt dispatch (touch, sunset button, encoder push) |
| `storage` | EEPROM page-buffer write, background programming |
| `power` | low-power pin defaults, race-free power-down, idle sleep; documents the standby configuration |
| `test_pattern` | bench pattern for `env:test_pwm` |
| `debug.h` | `DEBUG_LOG`, compiled out unless `NIGHTLAMP_DEBUG` |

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
| `test_sunset` | Lamp firmware with sunset durations in seconds (5/15/30/60 s). |
| `native` | Host unit tests (Unity). Needs gcc or clang on the PATH. |

Upload with a specific env: `pio run -e upload_custom -t upload`.

## Configuration

Everything is in [src/config.h](src/config.h); compile-time checks at its end reject inconsistent
values. Feature flags can also be set from `platformio.ini` (`build_flags = -DHAS_ENCODER_PUSH=1`).

| Flag | Default | Effect |
|---|---|---|
| `HAS_ENCODER_PUSH` | 0 | Encoder push on PA3 toggles warm white (`WARM_WHITE_R/G/B`) |
| `LOAD_SHARING_FET_FITTED` | 0 | USB LED current limit 300 mA instead of 50 mA |
| `SUNSET_RED_SHIFT` | 0 | Hue drifts towards red (up to `SUNSET_RED_SHIFT_MAX`) during the sunset |
| `LOW_BATT_BLINK` | 1 | Dim red blink when a touch is ignored because of the battery lockout |

Main tunables: `STAGE_LEVELS`, `LEVEL_FLOOR_PWM_COUNTS`, `POT_MIN_LEVEL`, `POT_CURVE_EXPONENT`,
`HUE_STEP_PER_DETENT`, `ENC_ACCEL_*`, `SUNSET_DURATION_MS`, `WB_*_LINEAR`, `GAMMA`, `LED_*`
(LED count, resistors, Vf), `V_DESIGN_MV`, `LOW_BATT_*`, `USB_LED_LIMIT_MA`, `STORE_DELAY_MS`.

**Visibility floor.** With 12-bit PWM and gamma 2.2, stage 1 (8 %) x pot minimum (3 %) would be
0.007 PWM counts, i.e. dark. The final level is therefore
`LEVEL_FLOOR + (1 - LEVEL_FLOOR) x stage x pot`, then x sunset factor. `LEVEL_FLOOR` (about 5.5 % with
the defaults) is derived so that the dimmest white-balanced channel still gets
`LEVEL_FLOOR_PWM_COUNTS` (2) at full hue intensity. The pot stays effective over its whole travel,
and a sunset still fades to 0.

## Bench checklist

1. **Fuses and flash**: `set_fuses`, then upload. The lamp must stay dark after power-up.
2. **PWM** (`env:test_pwm`): each channel ramps smoothly, no flicker at the dim end, correct
   colour order R, G, B; then a smooth colour wheel and an even level ramp.
3. **Touch**: on at the lowest stage; quick touches step 1 -> 2 -> 3 -> 1; a touch after > 1 s
   switches off. A touch right after power-up (QT1010 calibration) must not switch the lamp on by itself.
4. **Pot**: smooth over the whole range, lowest position still faintly visible in every stage, no
   flicker when the knob is left alone.
5. **Encoder**: exactly one hue step per detent, correct direction (`ENCODER_REVERSED`),
   acceleration when spun fast, no missed or double steps.
6. **EEPROM**: change the hue, wait > 4 s (or switch off), cut the power, power up, switch on: same hue.
7. **Sunset** (`env:test_sunset`): no effect while off; while on, fades over 5/15/30/60 s for the
   four DIP settings; pressing again restarts from the current brightness; a touch ends it; the
   lamp goes to standby at the end.
8. **Brightness vs. battery voltage**: on a bench supply, step 4.2 V -> 3.4 V: brightness and colour
   stay about the same. Below 3.3 V for 5 s: 2 s fade to off; touches then only give a short red
   blink until the supply is back above 3.5 V.
9. **USB**: plug in while lit -> brightness drops to the limit within ~0.3 s without colour shift;
   unplug -> back to normal. With the lamp locked out by a low battery, plugging USB in makes it
   usable again. Charging terminates with the lamp on (charger LED).
10. **Standby current**: see below.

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

## Sleep / wake and timing notes

- Power-down is entered race-free: interrupts off, check for latched touch/button events, then
  `sei; sleep` as one instruction pair, so an edge can never be lost between check and sleep.
- `millis()` stops in power-down. Everything time-based is re-armed when the lamp switches on (touch
  re-trigger filter, pot/USB/VDD timers, encoder acceleration, USB ramp), and nothing that runs while
  lit (fades, save delay) ever spans a power-down: the lamp only powers down when it is off, and
  switching off cancels the fade and saves pending changes first.
- All time comparisons use unsigned differences, so the 49.7-day `millis()` wrap is harmless
  (covered by the unit tests).
- USB plugged in or pulled out during standby: the pin is read fresh when the lamp is switched on
  (limit active from the first frame) and when a touch hits the low-battery lockout.
- Short busy waits that remain, all in drivers: pot settle at switch-on (0.5 ms), ADC readings
  (~0.2 ms), pull-up settle for the encoder (20 us) and DIP switches (10 us), finishing an EEPROM
  write before power-down (<= 4 ms, in idle sleep).

## Values to tune on the real hardware

| Value | Why / how |
|---|---|
| `LED_VF_*_MV` | Placeholders. Measure Vf per colour at ~5 mA. VDD compensation and the current model depend on them. |
| `LED_R_*_OHM`, `LED_COUNT` | Actual parts. With Vf(green/blue) ~3.0 V and `V_DESIGN_MV` 3.4 V, green/blue only get ~1.5 mA per die at full duty (0.4 V / 270 ohm): the compensation keeps every battery voltage at the 3.4 V brightness. Lower the green/blue resistors once Vf is known if the lamp is too dim. |
| `WB_*_LINEAR` | Start values from the mcd figures (equal luminous intensity per primary). Tune by eye on yellow, cyan, magenta. |
| `WARM_WHITE_R/G/B` | After the white balance. |
| `STAGE_LEVELS`, `LEVEL_FLOOR_PWM_COUNTS` | Night use: the dimmest stage should be just visible. |
| `POT_MIN_LEVEL`, `POT_CURVE_EXPONENT`, `POT_REVERSED`, `POT_SETTLE_US` | Feel of the knob; settle time if the wiper has a filter capacitor. |
| `ENCODER_REVERSED`, `HUE_STEP_PER_DETENT`, `ENC_ACCEL_*` | Direction and feel of the encoder. |
| `VDD_CAL_PERMILLE` | Compare the `debug` log with a multimeter (internal reference tolerance). |
| `V_DESIGN_MV`, `VDD_COMP_MIN/MAX_Q12` | Brightness reference voltage of the compensation and its limits. |
| `LOW_BATT_CUTOFF_MV`, `LOW_BATT_RESUME_MV` | Check against the cells' discharge curve under LED load. |
| `USB_LED_LIMIT_MA` | Must be below the TC4056A termination current (C/10 of its programmed charge current). |

Possible later improvement: if the dimmest levels look steppy (12-bit PWM gives only a handful of
counts there), temporal dithering of the PWM compare values in a TCA0 overflow ISR would add 3-4
bits of effective resolution at the dim end.
