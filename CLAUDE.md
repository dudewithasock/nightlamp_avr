# RGB LED night lamp firmware

Battery-powered RGB LED night lamp. C++ on PlatformIO (VS Code).
MCU: ATtiny1626 (tinyAVR 2-series, 20-pin, 1.8-5.5 V), megaTinyCore (Arduino framework),
programmed over UPDI with an Atmel-ICE. Very low standby current is a hard requirement.

## Hardware

- **Power:** 2x 18650 in parallel (~5200 mAh), 3.0-4.2 V, **no regulator**. The MCU runs
  directly from the battery (VDD 3.0-4.2 V; up to ~4.7 V if the lamp is fed from USB through a
  Schottky). Charger: TC4056A module (USB-C, protection DW01). The lamp must be usable
  while charging.
- **LEDs:** 6-10 plain 5050 RGB SMD LEDs (3 dies, separate anode and cathode per colour).
  Per colour, all dies are in parallel, each die with its **own series resistor**
  (starting values ~470 ohm red, ~270 ohm green/blue, to be tuned after measuring Vf).
  Typical Vf: red 2.0-2.4 V, green/blue 2.8-3.2 V. Typical brightness at 20 mA:
  red 600-800 mcd, green 1500-2000 mcd, blue 400-600 mcd. Each channel is low-side switched by an
  AO3400A N-MOSFET (100 kohm gate pull-down) driven by the MCU's PWM.
- **Touch:** AT42QT1010 module, OUT -> MCU pin (wake source). Draws ~40-50 uA, which dominates standby.
- **Brightness pot:** master brightness. Supplied from a GPIO that is only high while sampling.
- **Rotary encoder:** A/B for hue (colour wheel), mechanical, full-step detents.
- **Sunset button:** starts a slow fade-to-off. 2 DIP switches select the sunset duration.
- **USB detect:** USB 5 V through a 100 kohm / 220 kohm divider into a MCU pin.
- Optional footprint: AO3401A P-FET load-sharing circuit (drain=battery, source=lamp+,
  gate=USB 5 V with 100 kohm to GND, Schottky from USB 5 V to lamp+). Until it is fitted, the lamp
  runs directly from the charger's OUT+/OUT-, so the firmware must cap the LED current while USB is present.

## Proposed pins (verify against the ATtiny1626 datasheet and the megaTinyCore pin mapping; all in pins.h)

| Function | Pin | Notes |
|---|---|---|
| UPDI | PA0 | never reuse |
| Touch OUT | PA2 | async pin interrupt, wakes from power-down |
| Sunset button | PA6 | to GND, active low, async pin interrupt, wakes from power-down |
| Brightness pot wiper | PA4 | ADC |
| Pot supply switch | PA7 | output, high only while sampling |
| PWM R / G / B | PB0 / PB1 / PB2 | TCA0 WO0 / WO1 / WO2 |
| USB detect | PB3 | digital input from the divider |
| Encoder A / B | PC0 / PC1 | pull-ups only while the lamp is lit |
| DIP 1 / DIP 2 | PC2 / PC3 | pull-ups only while reading |
| Encoder push (optional) | PA3 | feature flag, default off |

If a pin does not support a function (e.g. TCA0 pin mapping, async wake), stop and tell me
instead of silently choosing another pin.

## Behaviour (target)

- Touch: a single touch while off turns the lamp on at the lowest of 3 brightness stages.
  Further touches within 1 s of the previous touch cycle to the next stage. A touch after a pause of
  more than 1 s turns the lamp off.
- Final brightness = stage level x pot level x sunset factor (all configurable). The pot never turns the
  lamp fully off (minimum level in config).
- Encoder turns the hue (relative, wraps around); the hue is stored in EEPROM after the encoder has
  been idle for a few seconds.
- Sunset button: only starts a fade to off from the current brightness over the duration chosen
  by the DIP switches (4 durations, e.g. 5/15/30/60 min). No effect while the lamp is off.
  A touch during the fade switches the lamp off immediately.
- Standby: when off, the MCU is in power-down with only touch and sunset pins active.

## Conventions

- C++ (C++17 if the toolchain allows), small modules under `src/`: `pins.h`, `config.h`, `pwm`,
  `color`, `ui_state`, `pot`, `encoder`, `storage`, `power`, `sunset`, `vdd`, `usb`.
- Keep pure logic (colour math, state machines, fade maths) free of Arduino and register access
  so it can be unit tested on the host. Hardware access lives in thin driver modules.
- All tunables in `config.h` with units in the names (`_MS`, `_MV`, `_OHM`, `_MA`).
- No blocking `delay()` in the main logic. Use `millis()` (megaTinyCore, TCB based). The MCU only needs
  timing while the lamp is on (idle sleep). Power-down is used only while the lamp is off.
- Do **not** use `analogWrite` on the PWM pins; configure TCA0 directly (it runs in 16-bit
  single-slope mode, so megaTinyCore's default split-mode setup must be reconfigured after `init()`).
- Never use Serial or debug output in the release build. A `DEBUG_LOG` macro that compiles out is fine.
- Write for low power: no polling loops that keep the CPU awake without need, unused pins as inputs with the
  input buffer disabled, no pull-ups on closed contacts.
- Work **only on the current step**. Make sure `pio run` builds without warnings. **Do not commit.**
  At the end, give a short summary, the bench test I should run, and a suggested commit message.
  Unclear points: make a reasonable decision, note it in the summary, and carry on.
